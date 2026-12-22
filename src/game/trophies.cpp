#include "game/trophies.h"

#include "xt/core/log.h"
#include "game/tags.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace tdgm::game::trophies {
namespace {

namespace names = sdk::names;
using progress::Change;
using progress::Outcome;
using sdk::ue::FName;
using sdk::ue::UObject;

constexpr std::string_view kUnlockedPath[] = {names::kUnlockedFlag};

struct Entry {
    FName tag;
    bool unlocked;
};

// Game thread only.
UObject* manager = nullptr;

sdk::ue::UClass* ManagerClass()
{
    return sdk::reflect::FindClass(names::kBendTrophyManager);
}

UObject* Manager()
{
    if (!sdk::engine::IsLive(manager)) {
        // GetTrophyManager is static, so it is called on the class default object.
        manager = sdk::call::CallGetter(sdk::reflect::DefaultObject(ManagerClass()), names::kGetTrophyManager);
    }
    return manager;
}

// A copy of the Trophies list, so the game can change the list while we unlock. Empty when it cannot be read.
std::optional<std::vector<Entry>> Entries(const UObject* trophies)
{
    const auto view = sdk::reflect::ReadArray(trophies, names::kTrophies);
    if (!view || !view->elementType) {
        return std::nullopt;
    }
    const sdk::ue::UProperty* tag = sdk::reflect::FindProperty(view->elementType, names::kTag);
    const auto flag = sdk::reflect::FindBoolPath(view->elementType, kUnlockedPath);
    if (!tag || !flag ||
        !sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(tag)), names::kStructProperty)) {
        return std::nullopt;
    }
    sdk::ue::UStruct* tagType = sdk::ue::StructOf(tag);
    const auto tagAt = static_cast<std::size_t>(sdk::ue::OffsetOf(tag));
    std::vector<Entry> entries;
    entries.reserve(static_cast<std::size_t>(view->count));
    for (std::int32_t i = 0; i < view->count; ++i) {
        const std::byte* element = view->At(i);
        const auto name = tags::Read(element + tagAt, tagType);
        if (!name) {
            return std::nullopt;
        }
        entries.push_back({*name, flag->Read(element)});
    }
    return entries;
}

}

const char* MissingUnlockAll()
{
    sdk::ue::UClass* type = ManagerClass();
    const bool found = sdk::reflect::FindFunction(type, names::kGetTrophyManager) &&
                       sdk::reflect::FindFunction(type, names::kUnlock) &&
                       sdk::reflect::FindProperty(type, names::kTrophies);
    return found ? nullptr : "Needs BendTrophyManager.Unlock. Not found in this game build.";
}

Change UnlockAll()
{
    UObject* trophies = Manager();
    const auto entries = trophies ? Entries(trophies) : std::nullopt;
    if (!entries) {
        xt::log::Info("trophies: no trophy manager yet");
        return {Outcome::NotLoaded};
    }
    int locked = 0;
    for (const Entry& entry : *entries) {
        locked += entry.unlocked ? 0 : 1;
    }
    xt::log::Info("trophies: {} in all, {} still locked", entries->size(), locked);
    if (locked == 0) {
        return {Outcome::Nothing};
    }
    sdk::ue::UFunction* unlock = sdk::reflect::FindFunction(sdk::ue::ClassOf(trophies), names::kUnlock);
    int asked = 0;
    for (const Entry& entry : *entries) {
        if (entry.unlocked) {
            continue;
        }
        sdk::call::Params params(unlock);
        // Without the force flag the game skips any it already counts as unlocked.
        if (!tags::Set(params, names::kTrophyTag, entry.tag) || !params.SetBool(names::kForceUnlock, false) ||
            !sdk::call::Invoke(trophies, params)) {
            return {asked > 0 ? Outcome::Done : Outcome::Failed, asked};
        }
        xt::log::Info("trophies: unlocked {}", sdk::engine::NameToString(entry.tag));
        ++asked;
    }
    return {Outcome::Done, asked};
}

std::optional<readout::Value> Unlocked()
{
    UObject* trophies = Manager();
    const auto entries = trophies ? Entries(trophies) : std::nullopt;
    if (!entries || entries->empty()) {
        return std::nullopt;
    }
    std::int64_t unlocked = 0;
    for (const Entry& entry : *entries) {
        unlocked += entry.unlocked ? 1 : 0;
    }
    return readout::Value{unlocked, static_cast<std::int64_t>(entries->size())};
}

}
