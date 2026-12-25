#include "game/discover.h"

#include "xt/core/log.h"
#include "game/completion.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tdgm::game::discover {
namespace {

namespace names = sdk::names;
using progress::Change;
using progress::Outcome;
using sdk::ue::UObject;

// Regions is a fixed array of eight. The game's own GetAll functions walk the same eight.
constexpr std::int32_t kRegionCount = 8;

// A larger count means a bad read. The game has a few dozen of each.
constexpr std::int32_t kMaxPlaces = 1024;

// Infestations and camps have no discover call. A nest zone's flag is not saved, and a camp is found by its own
// actor when the player walks in, which also runs camp and story steps. Both are left alone.
// The lists come from the regions data because the save writes exactly those objects. The game mode's AllBunkers
// is every object of the class at load, and most of those are gone later.
struct Kind {
    std::string_view label;
    // The list each region keeps.
    std::string_view list;
    std::string_view type;
    // The game's own call, with no parameters. It sets the Discovered flag the save writes. Only the bunker call
    // also shows the map icon. The NERO call writes a separate copy instead while a Horde Assault mission runs.
    std::string_view discover;
};

constexpr Kind kKinds[] = {
    {"ambush camps", names::kBunkers, names::kBendBunkerData, names::kDiscoverBunker},
    {"NERO checkpoints", names::kNeroCheckpoints, names::kBendNeroCheckpointData, names::kSetCheckpointDiscovered},
    {"NERO research sites", names::kNeroSites, names::kBendNeroCheckpointData, names::kSetCheckpointDiscovered},
};

struct Counts {
    int places = 0;
    int discovered = 0;
    int already = 0;
    int failed = 0;
};

struct Regions {
    const std::byte* first = nullptr;
    sdk::ue::UStruct* type = nullptr;
    std::size_t stride = 0;
};

bool regionsWarned = false;

std::optional<Regions> FindRegions(const UObject* data)
{
    sdk::ue::UClass* type = sdk::ue::ClassOf(data);
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(type, names::kRegions);
    const std::int32_t at = field ? sdk::ue::OffsetOf(field) : -1;
    const std::int32_t stride = field ? sdk::ue::ElementSizeOf(field) : 0;
    if (at < 0 || stride <= 0 || at + kRegionCount * stride > sdk::ue::PropertiesSizeOf(type)) {
        if (!regionsWarned) {
            regionsWarned = true;
            xt::log::Warn("discover: Regions at {} of {} bytes does not fit", at, stride);
        }
        return std::nullopt;
    }
    return Regions{reinterpret_cast<const std::byte*>(data) + at, sdk::ue::StructOf(field),
                   static_cast<std::size_t>(stride)};
}

void DiscoverPlace(UObject* place, const Kind& kind, Counts& counts)
{
    ++counts.places;
    const auto found = sdk::reflect::ReadBool(place, names::kDiscovered);
    if (!found) {
        ++counts.failed;
        return;
    }
    if (*found) {
        ++counts.already;
        return;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(place), kind.discover));
    if (sdk::call::Invoke(place, params) && sdk::reflect::ReadBool(place, names::kDiscovered).value_or(false)) {
        ++counts.discovered;
    } else {
        xt::log::Warn("discover: {} refused", sdk::engine::ObjectName(place));
        ++counts.failed;
    }
}

Counts DiscoverKind(const Regions& regions, const Kind& kind)
{
    Counts counts;
    for (std::int32_t region = 0; region < kRegionCount; ++region) {
        const std::byte* base = regions.first + static_cast<std::size_t>(region) * regions.stride;
        const auto places = sdk::reflect::ReadArray(base, regions.type, kind.list);
        if (!places || !places->holdsObjects || places->count > kMaxPlaces) {
            xt::log::Warn("discover {}: list of region {} not read", kind.label, region);
            ++counts.failed;
            continue;
        }
        for (std::int32_t i = 0; i < places->count; ++i) {
            UObject* place = places->ObjectAt(i);
            if (sdk::engine::IsLive(place)) {
                DiscoverPlace(place, kind, counts);
            }
        }
    }
    xt::log::Info("discover {}: {} in all, discovered {}, {} already, {} failed", kind.label, counts.places,
                    counts.discovered, counts.already, counts.failed);
    return counts;
}

}

const char* Missing()
{
    sdk::ue::UClass* regions = sdk::reflect::FindClass(names::kBendRegionsData);
    if (!sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMode), names::kRegionsData)) {
        return "Needs BendGameMode.RegionsData. Not found in this game build.";
    }
    for (const Kind& kind : kKinds) {
        const std::string_view path[] = {names::kRegions, kind.list};
        if (!sdk::reflect::PathOffset(regions, path, names::kArrayProperty)) {
            return "Needs the BendRegionsData camp and checkpoint lists. Not found in this game build.";
        }
        sdk::ue::UClass* type = sdk::reflect::FindClass(kind.type);
        if (!sdk::reflect::FindFunction(type, kind.discover) || !sdk::reflect::FindProperty(type, names::kDiscovered)) {
            return "Needs DiscoverBunker and SetCheckpointDiscovered. Not found in this game build.";
        }
    }
    return nullptr;
}

Change DiscoverAll()
{
    UObject* mode = completion::GameMode();
    UObject* data = mode ? sdk::reflect::ReadObject(mode, names::kRegionsData) : nullptr;
    if (!sdk::engine::IsLive(data)) {
        xt::log::Info("discover: not loaded yet");
        return {Outcome::NotLoaded};
    }
    const auto regions = FindRegions(data);
    if (!regions) {
        return {Outcome::Failed};
    }
    Counts all;
    for (const Kind& kind : kKinds) {
        const Counts counts = DiscoverKind(*regions, kind);
        all.discovered += counts.discovered;
        all.already += counts.already;
        all.failed += counts.failed;
    }
    if (all.discovered > 0) {
        return {Outcome::Done, all.discovered};
    }
    return {all.failed > 0 ? Outcome::Failed : Outcome::Nothing};
}

}
