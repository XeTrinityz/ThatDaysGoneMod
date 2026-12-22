#include "game/completion.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/tags.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace tdgm::game::completion {
namespace {

namespace names = sdk::names;
using sdk::ue::FName;
using sdk::ue::UObject;

// Regions is a fixed array of eight. The game's own GetAll functions walk the same eight.
constexpr std::int32_t kRegionCount = 8;

// Game thread only.
UObject* gameMode = nullptr;
UObject* regionsData = nullptr;
bool layoutWarned = false;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool IsOfClass(const UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

UObject* RegionsData()
{
    if (sdk::engine::IsLive(regionsData)) {
        return regionsData;
    }
    UObject* mode = GameMode();
    regionsData = mode ? sdk::reflect::ReadObject(mode, names::kRegionsData) : nullptr;
    return regionsData;
}

struct Regions {
    const std::byte* first;
    sdk::ue::UStruct* type;
    std::size_t stride;
};

std::optional<Regions> FindRegions(const UObject* data)
{
    sdk::ue::UClass* type = sdk::ue::ClassOf(data);
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(type, names::kRegions);
    if (!field || !IsOfClass(field, names::kStructProperty)) {
        return std::nullopt;
    }
    const std::int32_t at = sdk::ue::OffsetOf(field);
    const std::int32_t stride = sdk::ue::ElementSizeOf(field);
    // Eight regions that do not fit in the object mean the layout is not the one this was written for.
    if (at < 0 || stride <= 0 || at + kRegionCount * stride > sdk::ue::PropertiesSizeOf(type)) {
        if (!layoutWarned) {
            layoutWarned = true;
            xt::log::Warn("collectibles: Regions at {} of {} bytes does not fit", at, stride);
        }
        return std::nullopt;
    }
    return Regions{reinterpret_cast<const std::byte*>(data) + at, sdk::ue::StructOf(field),
                   static_cast<std::size_t>(stride)};
}

std::optional<std::vector<FName>> Tags(const UObject* data, std::string_view list)
{
    const auto regions = FindRegions(data);
    if (!regions) {
        return std::nullopt;
    }
    std::vector<FName> found;
    for (std::int32_t region = 0; region < kRegionCount; ++region) {
        const std::byte* base = regions->first + static_cast<std::size_t>(region) * regions->stride;
        const auto view = sdk::reflect::ReadArray(base, regions->type, list);
        if (!view) {
            return std::nullopt;
        }
        for (std::int32_t i = 0; i < view->count; ++i) {
            const auto tag = tags::Read(view->At(i), view->elementType);
            if (!tag) {
                return std::nullopt;
            }
            found.push_back(*tag);
        }
    }
    return found;
}

// Game thread only. Other PlayerExperienceLevel objects exist and read 0, so go through the player's controller.
UObject* Experience()
{
    UObject* manager = sdk::call::CallGetter(session::PlayerController(), names::kGetAttributeManager);
    return manager ? sdk::reflect::ReadObject(manager, names::kPlayerExperienceLevel) : nullptr;
}

std::optional<std::int32_t> CallInt(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetInt(names::kReturnValue) : std::nullopt;
}

std::optional<readout::Value> Count(std::string_view function)
{
    UObject* data = RegionsData();
    if (!data) {
        return std::nullopt;
    }
    // A zeroed buffer asks for the whole map, not one region.
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(data), function));
    if (!sdk::call::Invoke(data, params)) {
        return std::nullopt;
    }
    const auto done = params.GetInt(names::kReturnValue);
    const auto total = params.GetInt(names::kTotalCount);
    if (!done || !total || *total <= 0) {
        return std::nullopt;
    }
    return readout::Value{*done, *total};
}

}

UObject* GameMode()
{
    // A found game mode is kept, because each search walks the whole object table.
    if (!sdk::engine::IsLive(gameMode)) {
        gameMode = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kBendGameMode));
    }
    return gameMode;
}

std::optional<std::vector<FName>> RegionTags(std::string_view list)
{
    const UObject* data = RegionsData();
    return data ? Tags(data, list) : std::nullopt;
}

const char* MissingCounts()
{
    if (!sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMode), names::kRegionsData)) {
        return "Needs BendGameMode.RegionsData. Not found in this game build.";
    }
    const std::string_view counts[] = {
        names::kGetNestingZoneCompletedCount,   names::kGetNeroCheckpointsCompletedCount,
        names::kGetBunkersCompletedCount,       names::kGetHordeCompletedCount,
        names::kGetEncampmentJobCompletedCount, names::kGetEncampmentDiscoveredCount,
        names::kGetCompletionPercentage,
    };
    for (const std::string_view count : counts) {
        if (!HasFunction(names::kBendRegionsData, count)) {
            return "Needs the BendRegionsData counts. Not found in this game build.";
        }
    }
    return nullptr;
}

std::optional<readout::Value> Infestations()
{
    return Count(names::kGetNestingZoneCompletedCount);
}

std::optional<readout::Value> NeroCheckpoints()
{
    return Count(names::kGetNeroCheckpointsCompletedCount);
}

std::optional<readout::Value> AmbushCamps()
{
    return Count(names::kGetBunkersCompletedCount);
}

std::optional<readout::Value> Hordes()
{
    return Count(names::kGetHordeCompletedCount);
}

std::optional<readout::Value> CampJobs()
{
    return Count(names::kGetEncampmentJobCompletedCount);
}

std::optional<readout::Value> CampsFound()
{
    return Count(names::kGetEncampmentDiscoveredCount);
}

std::optional<readout::Value> WorldCompletion()
{
    UObject* data = RegionsData();
    if (!data) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(data), names::kGetCompletionPercentage));
    if (!sdk::call::Invoke(data, params)) {
        return std::nullopt;
    }
    const auto total = params.GetInt(names::kTotalCount);
    const auto share = params.GetFloat(names::kReturnValue);
    if (!total || *total <= 0 || !share || !std::isfinite(*share)) {
        return std::nullopt;
    }
    return readout::Value{std::lround(std::clamp(*share, 0.0f, 1.0f) * 100.0f), std::nullopt, true};
}

std::optional<readout::Value> Xp()
{
    // The game keeps lifetime XP. Its menu shows the XP earned into this level out of what the level needs.
    UObject* experience = Experience();
    const auto current = CallInt(experience, names::kGetCurrentExperience);
    if (!current) {
        return std::nullopt;
    }
    const auto base = sdk::reflect::ReadInt(experience, names::kBaseXPForLevel);
    const auto needed = sdk::reflect::ReadInt(experience, names::kRequiredXPForLevel);
    if (!base || !needed || *needed <= 0 || *current < *base) {
        return readout::Value{*current};
    }
    return readout::Value{*current - *base, *needed};
}

}
