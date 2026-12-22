#include "game/places.h"

#include "xt/core/log.h"
#include "game/objective.h"
#include "game/places_jobs.h"
#include "game/places_kinds.h"
#include "game/places_story.h"
#include "game/teleport.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <map>
#include <optional>
#include <unordered_map>
#include <utility>

namespace tdgm::game::places {
namespace {

namespace names = sdk::names;
using sdk::ue::FVector;
using sdk::ue::UObject;

// Caps on counts read from game memory, well above what the game holds. A larger count means a bad read.
constexpr std::int32_t kMaxBuckets = 64;
constexpr std::int32_t kMaxPerBucket = 4096;
constexpr std::int32_t kMaxStructSize = 0x100;

// A missed manager is looked for at most once a second, since a miss walks the object table.
constexpr auto kRetry = std::chrono::seconds(1);

using places_kinds::Bucket;

// A marker seen before. Its name and component cost a call each, so they are asked once.
struct Seen {
    std::uint8_t type;
    Kind kind;
    UObject* component;
    std::string name;
    FVector at;
};

// Game thread only.
bool layoutFound = false;
UObject* manager = nullptr;
std::chrono::steady_clock::time_point nextManagerSearch;
const UObject* loggedFor = nullptr;
std::unordered_map<const UObject*, Seen> seen;
std::unordered_map<std::string, UObject*> keys;

using sdk::reflect::ArrayView;

std::optional<ArrayView> Capped(std::optional<ArrayView> array, std::int32_t cap)
{
    return array && array->count <= cap ? array : std::nullopt;
}

bool IsOfClass(const UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

// MapLocations on the manager is an array of MapLocationList, each holding Locations.
bool FindLayout()
{
    if (layoutFound) {
        return true;
    }
    const sdk::ue::UProperty* buckets =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMapLocationMgr), names::kMapLocations);
    const sdk::ue::UProperty* inner =
        buckets && IsOfClass(buckets, names::kArrayProperty) ? sdk::ue::InnerOf(buckets) : nullptr;
    sdk::ue::UStruct* list =
        sdk::engine::IsLive(inner) && IsOfClass(inner, names::kStructProperty) ? sdk::ue::StructOf(inner) : nullptr;
    const sdk::ue::UProperty* locations = sdk::reflect::FindProperty(list, names::kLocations);
    if (!locations || !IsOfClass(locations, names::kArrayProperty)) {
        return false;
    }
    const std::int32_t stride = sdk::ue::ElementSizeOf(inner);
    const std::int32_t at = sdk::ue::OffsetOf(locations);
    if (at < 0 || at + sdk::offsets::kScriptArraySize > stride || stride > kMaxStructSize) {
        xt::log::Warn("places: MapLocationList is {} bytes with Locations at {}", stride, at);
        return false;
    }
    layoutFound = true;
    return true;
}

UObject* Manager()
{
    if (sdk::engine::IsLive(manager)) {
        return manager;
    }
    manager = nullptr;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextManagerSearch) {
        return nullptr;
    }
    nextManagerSearch = now + kRetry;
    // GetMapLocationMgr is static, so it is called on the class default object.
    UObject* found = sdk::call::CallGetter(
        sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kMapLocationMgr)), names::kGetMapLocationMgr);
    if (sdk::engine::IsLive(found)) {
        manager = found;
        xt::log::Info("places: marker manager {}", sdk::engine::ObjectName(manager));
    }
    return manager;
}

std::optional<FVector> Position(UObject* location)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(location), names::kPosition));
    if (!sdk::call::Invoke(location, params)) {
        return std::nullopt;
    }
    const auto at = params.GetVector(names::kReturnValue);
    // A marker whose component is gone gives the origin.
    if (!at || (at->x == 0.0f && at->y == 0.0f && at->z == 0.0f)) {
        return std::nullopt;
    }
    return at;
}

// GetLocationName or GetLocationDescription.
std::string Text(UObject* location, std::string_view function)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(location), function));
    if (!sdk::call::Invoke(location, params)) {
        return {};
    }
    return params.GetString(names::kReturnValue).value_or(std::string());
}

std::optional<ArrayView> BucketAt(const ArrayView& buckets, std::int32_t index)
{
    return Capped(sdk::reflect::ReadArray(buckets.At(index), buckets.elementType, names::kLocations), kMaxPerBucket);
}

// Once per manager, so the counts can be checked against the map. True on the pass that logged.
bool LogBuckets(const UObject* current, const ArrayView& buckets)
{
    if (current == loggedFor) {
        return false;
    }
    loggedFor = current;
    std::string sizes;
    for (std::int32_t i = 0; i < buckets.count; ++i) {
        const auto bucket = BucketAt(buckets, i);
        sizes += std::format(" {}", bucket ? bucket->count : -1);
    }
    xt::log::Info("places: {} buckets, sizes{}", buckets.count, sizes);
    return true;
}

// The cached marker, or a new one when it is new or changed bucket. Job markers are asked again each pass, since the
// game reuses them for the next objective. Null when its position cannot be read yet, or when it was already listed
// this pass.
const Seen* Remember(UObject* location, const Bucket& bucket, std::unordered_map<const UObject*, Seen>& next)
{
    if (next.contains(location)) {
        return nullptr;
    }
    if (const auto old = seen.find(location); old != seen.end() && old->second.type == bucket.value && !bucket.job) {
        return &next.insert_or_assign(location, std::move(old->second)).first->second;
    }
    const auto at = Position(location);
    if (!at) {
        return nullptr;
    }
    UObject* component = sdk::call::CallGetter(location, names::kGetMiniMapLocationComponent);
    std::string name = Text(location, names::kGetLocationName);
    if (bucket.job) {
        name = places_jobs::Label(std::move(name), Text(location, names::kGetLocationDescription));
    } else if (name.empty() && bucket.generic.empty()) {
        // Some markers carry their title in the description, with no name.
        name = Text(location, names::kGetLocationDescription);
    }
    Seen entry{bucket.value, places_kinds::KindOf(bucket, component), component, std::move(name), *at};
    return &next.insert_or_assign(location, std::move(entry)).first->second;
}

struct Found {
    UObject* location;
    const Bucket* bucket;
    const Seen* cached;
};

// "Fuel near Copeland's Camp", after the closest named place. Just the kind when there is none.
std::string NearName(const Found& item, const std::vector<Found>& found)
{
    const Seen* closest = nullptr;
    float closestDistance = 0.0f;
    for (const Found& other : found) {
        if (!other.bucket->generic.empty() || other.cached->name.empty() || other.bucket->job ||
            other.cached->kind == Kind::Story) {
            continue;
        }
        const float dx = other.cached->at.x - item.cached->at.x;
        const float dy = other.cached->at.y - item.cached->at.y;
        const float distance = dx * dx + dy * dy;
        if (!closest || distance < closestDistance) {
            closest = other.cached;
            closestDistance = distance;
        }
    }
    return closest ? std::format("{} near {}", item.bucket->generic, closest->name) : std::string(item.bucket->generic);
}

void LogCounts(std::string_view what, const std::map<std::string, int>& counts)
{
    for (const auto& [line, count] : counts) {
        xt::log::Info("places: {} {} x{}", what, line, count);
    }
}

}

const char* Missing()
{
    sdk::ue::UClass* locationClass = sdk::reflect::FindClass(names::kMapLocation);
    const bool found =
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kMapLocationMgr), names::kGetMapLocationMgr) &&
        FindLayout() && sdk::reflect::FindFunction(locationClass, names::kGetLocationName) &&
        sdk::reflect::FindFunction(locationClass, names::kPosition) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMiniMapLocationComponent), names::kLocationType);
    return found ? nullptr : "Needs MapLocationMgr.GetMapLocationMgr. Not found in this game build.";
}

std::vector<Marker> Markers()
{
    std::vector<Marker> markers;
    keys.clear();
    UObject* current = Manager();
    sdk::ue::UClass* locationClass = sdk::reflect::FindClass(names::kMapLocation);
    const std::span<const Bucket> wanted = places_kinds::Buckets();
    if (!current || !FindLayout() || !locationClass || wanted.empty()) {
        return markers;
    }
    const auto here = teleport::Here();
    if (!here) {
        return markers;
    }
    const auto buckets = Capped(sdk::reflect::ReadArray(current, names::kMapLocations), kMaxBuckets);
    if (!buckets || !buckets->elementType) {
        return markers;
    }
    const bool logPass = LogBuckets(current, *buckets);

    std::vector<Found> found;
    std::unordered_map<const UObject*, Seen> next;
    std::map<std::string, int> dropped;
    std::map<std::string, int> sorted;
    for (const Bucket& bucket : wanted) {
        const auto locations = BucketAt(*buckets, bucket.value);
        if (!locations) {
            continue;
        }
        for (std::int32_t i = 0; i < locations->count; ++i) {
            UObject* location = locations->ObjectAt(i);
            if (!sdk::engine::IsLive(location) || !sdk::reflect::IsA(location, locationClass)) {
                if (logPass) {
                    ++dropped[std::format("not a map location {}", bucket.entry)];
                }
                continue;
            }
            const Seen* entry = Remember(location, bucket, next);
            if (!entry) {
                if (logPass) {
                    ++dropped[std::format("no position or seen twice {}", bucket.entry)];
                }
                continue;
            }
            // Nameless markers are leftovers that were never placed. bHidden is not used, since the map still shows
            // most markers that carry it, infestations included.
            const char* drop = entry->name.empty() && bucket.generic.empty() ? "unnamed" : nullptr;
            if (logPass && drop) {
                ++dropped[std::format("{} {}", drop, bucket.entry)];
            } else if (logPass) {
                ++sorted[std::format("{} as {}, {}", bucket.entry, places_kinds::KindName(entry->kind),
                                     places_kinds::Describe(entry->component))];
            }
            if (!drop) {
                found.push_back({location, &bucket, entry});
            }
        }
    }
    // A swap keeps every element where it is, so the pointers in found stay good.
    seen.swap(next);
    if (logPass) {
        LogCounts("left out", dropped);
        LogCounts("listed", sorted);
    }
    std::vector<places_jobs::Candidate> candidates;
    candidates.reserve(found.size());
    for (const Found& item : found) {
        const float dx = item.cached->at.x - here->x;
        const float dy = item.cached->at.y - here->y;
        candidates.push_back({item.cached->name, item.cached->component, dx * dx + dy * dy, item.bucket->job,
                              item.cached->kind == Kind::Story});
    }
    const std::vector<bool> keep = places_jobs::Keep(candidates, logPass);
    std::vector<Found> kept;
    for (std::size_t i = 0; i < found.size(); ++i) {
        if (keep[i]) {
            kept.push_back(found[i]);
        }
    }
    found.swap(kept);

    // A name that repeats within a bucket gets the object's slot added, so each key is still unique.
    std::map<std::pair<std::string_view, std::string_view>, int> uses;
    for (const Found& item : found) {
        ++uses[{item.bucket->entry, item.cached->name}];
    }
    std::vector<places_story::Candidate> grouped;
    grouped.reserve(found.size());
    for (const Found& item : found) {
        grouped.push_back(
            {item.cached->name, item.cached->component, item.cached->at, item.cached->kind, item.bucket->job});
    }
    const std::vector<places_story::Story> stories = places_story::Group(grouped, logPass);
    markers.reserve(found.size());
    for (std::size_t i = 0; i < found.size(); ++i) {
        const Found& item = found[i];
        if (stories[i].drop) {
            continue;
        }
        const std::string_view entry = item.bucket->entry;
        std::string key = uses[{entry, item.cached->name}] > 1
                              ? std::format("{}|{}|{}", entry, item.cached->name,
                                            sdk::ue::InternalIndexOf(item.location))
                              : std::format("{}|{}", entry, item.cached->name);
        const float dx = item.cached->at.x - here->x;
        const float dy = item.cached->at.y - here->y;
        const float dz = item.cached->at.z - here->z;
        // Centimetres to metres.
        const float metres = std::sqrt(dx * dx + dy * dy + dz * dz) / 100.0f;
        keys.insert_or_assign(key, item.location);
        std::string name = item.bucket->generic.empty() ? item.cached->name : NearName(item, found);
        const Kind kind = stories[i].campJob ? Kind::CampJob : item.cached->kind;
        markers.push_back({std::move(key), std::move(name), kind, metres, stories[i].storyline, stories[i].order});
    }
    return markers;
}

const char* Go(std::string_view key, bool bringBike)
{
    const auto it = keys.find(std::string(key));
    if (it == keys.end()) {
        return "Place not loaded.";
    }
    UObject* location = it->second;
    if (!sdk::engine::IsLive(location) || !sdk::reflect::IsA(location, sdk::reflect::FindClass(names::kMapLocation))) {
        xt::log::Info("places: {} is gone", key);
        return "Place not loaded.";
    }
    // Asked again, since a marker on a moving actor moves.
    const auto at = Position(location);
    if (!at) {
        return "Place not loaded.";
    }
    const UObject* component = sdk::call::CallGetter(location, names::kGetMiniMapLocationComponent);
    // A mission's map marker stays where its objective was placed. The current step can be elsewhere, even on the bike.
    if (objective::OwnedByObjective(component)) {
        if (const auto target = objective::Current(*at); target && target->mission) {
            xt::log::Info("places: {} goes to the current objective", key);
            return teleport::GoToObjective(*target, bringBike) ? nullptr : "No safe spot there.";
        }
    }
    const auto here = teleport::Here();
    const float yaw = here ? here->yaw : 0.0f;
    const char* why = "";
    bool moved = false;
    if (const auto spot = places_kinds::FastTravelSpot(component, *at, why)) {
        xt::log::Info("places: {} lands on its fast travel spot at {:.0f} {:.0f} {:.0f}", key, spot->x, spot->y,
                        spot->z);
        moved = teleport::GoLand({spot->x, spot->y, spot->z, yaw}, bringBike);
    } else {
        xt::log::Info("places: {} {}, landing under the marker", key, why);
        moved = teleport::GoLand({at->x, at->y, at->z, yaw}, bringBike, teleport::kMarkerBand);
    }
    return moved ? nullptr : "No safe spot there.";
}

}
