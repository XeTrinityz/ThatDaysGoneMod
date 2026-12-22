#include "game/progress_clear.h"

#include "xt/core/log.h"
#include "game/completion.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::progress_clear {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Regions is a fixed array of eight. The game's own GetAll functions walk the same eight.
constexpr std::int32_t kRegionCount = 8;

// A larger count means a bad read. The game has twelve.
constexpr std::int32_t kMaxCheckpoints = 256;

// Game thread only.
bool layoutWarned = false;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

// The regions data lists only the checkpoints the save writes. The game mode's AllNeroCheckpoints also holds the
// research sites and objects that are gone later.
std::optional<std::vector<UObject*>> Checkpoints()
{
    UObject* mode = completion::GameMode();
    UObject* data = mode ? sdk::reflect::ReadObject(mode, names::kRegionsData) : nullptr;
    if (!sdk::engine::IsLive(data)) {
        return std::nullopt;
    }
    sdk::ue::UClass* type = sdk::ue::ClassOf(data);
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(type, names::kRegions);
    const std::int32_t at = field ? sdk::ue::OffsetOf(field) : -1;
    const std::int32_t stride = field ? sdk::ue::ElementSizeOf(field) : 0;
    if (at < 0 || stride <= 0 || at + kRegionCount * stride > sdk::ue::PropertiesSizeOf(type)) {
        if (!layoutWarned) {
            layoutWarned = true;
            xt::log::Warn("checkpoints: Regions at {} of {} bytes does not fit", at, stride);
        }
        return std::nullopt;
    }
    const auto* first = reinterpret_cast<const std::byte*>(data) + at;
    std::vector<UObject*> found;
    for (std::int32_t region = 0; region < kRegionCount; ++region) {
        const auto list = sdk::reflect::ReadArray(first + static_cast<std::size_t>(region) * stride,
                                                  sdk::ue::StructOf(field), names::kNeroCheckpoints);
        if (!list || !list->holdsObjects || list->count > kMaxCheckpoints) {
            return std::nullopt;
        }
        for (std::int32_t i = 0; i < list->count; ++i) {
            if (UObject* place = list->ObjectAt(i); sdk::engine::IsLive(place)) {
                found.push_back(place);
            }
        }
    }
    return found;
}

void CallPlain(UObject* place, std::string_view function)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(place), function));
    sdk::call::Invoke(place, params);
}

// In play a checkpoint is found, then cleared, then its injector is taken. The map icon reads Cleared, but the
// game's counts and completion percent only count InjectorUsed, so all three steps run in that order.
bool Finish(UObject* place)
{
    if (!sdk::reflect::ReadBool(place, names::kDiscovered).value_or(true)) {
        CallPlain(place, names::kSetCheckpointDiscovered);
    }
    if (!sdk::reflect::ReadBool(place, names::kCleared).value_or(false)) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(place), names::kSetCheckpointClear));
        if (!params.SetBool(names::kIsCleared, true) || !sdk::call::Invoke(place, params)) {
            return false;
        }
    }
    CallPlain(place, names::kSetInjectorUsed);
    return sdk::reflect::ReadBool(place, names::kCleared).value_or(false) &&
           sdk::reflect::ReadBool(place, names::kInjectorUsed).value_or(false);
}

}

const char* MissingCheckpoints()
{
    const std::string_view path[] = {names::kRegions, names::kNeroCheckpoints};
    const bool found =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMode), names::kRegionsData) &&
        sdk::reflect::PathOffset(sdk::reflect::FindClass(names::kBendRegionsData), path, names::kArrayProperty) &&
        HasFunction(names::kBendNeroCheckpointData, names::kSetCheckpointClear) &&
        HasFunction(names::kBendNeroCheckpointData, names::kSetCheckpointDiscovered) &&
        HasFunction(names::kBendNeroCheckpointData, names::kSetInjectorUsed) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendNeroCheckpointData), names::kCleared) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendNeroCheckpointData), names::kInjectorUsed) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendNeroCheckpointData), names::kDiscovered);
    return found ? nullptr : "Needs the BendNeroCheckpointData setters. Not found in this game build.";
}

const char* MissingHordeAssaultItems()
{
    return HasFunction(names::kDLCGameplayStatics, names::kGiveAllItemsBP)
               ? nullptr
               : "Needs DLCGameplayStatics.GiveAllItemsBP. Not found in this game build.";
}

Change ClearCheckpoints()
{
    // The game's setter writes the Horde Assault copy during a run, so the story save would not change.
    if (session::InHordeAssault()) {
        return {Outcome::InHordeAssault};
    }
    const auto places = Checkpoints();
    if (!places) {
        xt::log::Info("checkpoints: not loaded yet");
        return {Outcome::NotLoaded};
    }
    int done = 0;
    int already = 0;
    int failed = 0;
    for (UObject* place : *places) {
        if (sdk::reflect::ReadBool(place, names::kInjectorUsed).value_or(false)) {
            ++already;
        } else if (Finish(place)) {
            ++done;
        } else {
            xt::log::Warn("checkpoints: {} refused", sdk::engine::ObjectName(place));
            ++failed;
        }
    }
    xt::log::Info("checkpoints: {} in all, done {}, {} already, {} failed", places->size(), done, already, failed);
    if (done > 0) {
        return {Outcome::Done, done};
    }
    return {failed > 0 ? Outcome::Failed : Outcome::Nothing};
}

Change GiveHordeAssaultItems()
{
    if (session::InHordeAssault()) {
        return {Outcome::InHordeAssault};
    }
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kDLCGameplayStatics);
    UObject* statics = sdk::reflect::DefaultObject(type);
    if (!statics || !session::Pawn()) {
        xt::log::Info("horde assault items: not loaded yet");
        return {Outcome::NotLoaded};
    }
    // Static and without parameters. It finds the Horde Assault profile through the game instance and does nothing
    // when there is none.
    sdk::call::Params params(sdk::reflect::FindFunction(type, names::kGiveAllItemsBP));
    if (!sdk::call::Invoke(statics, params)) {
        return {Outcome::Failed};
    }
    xt::log::Info("horde assault items: GiveAllItemsBP ran");
    return {Outcome::Done};
}

}
