#include "game/places_kinds.h"

#include "xt/core/log.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <vector>

namespace tdgm::game::places_kinds {
namespace {

namespace names = sdk::names;
using places::Kind;
using sdk::ue::FVector;
using sdk::ue::UObject;

// A fast travel spot further than this from its marker is a bad read. Centimetres.
constexpr float kMaxSpotDistance = 30000.0f;

struct BucketName {
    std::string_view entry;
    Kind kind;
    std::string_view generic;
    bool job = false;
};

// Story starts sit in the objective buckets. Side storyline jobs show their next objective in the job buckets.
constexpr BucketName kBucketNames[] = {
    {names::kMapObjective, Kind::Story, {}},
    {names::kMapSideObjective, Kind::Story, {}},
    {names::kMapMission, Kind::Story, {}},
    {names::kMapJob, Kind::Story, {}, true},
    {names::kMapJobObjective, Kind::Story, {}, true},
    {names::kMapJobGiver, Kind::JobGiver, {}, true},
    {names::kMapObjectiveRegion, Kind::Story, {}, true},
    {names::kMapEncampment, Kind::Camp, {}},
    {names::kMapSafeHouse, Kind::Safehouse, {}},
    {names::kMapCampSite, Kind::Safehouse, {}},
    {names::kMapNeroCheckpoint, Kind::Checkpoint, {}},
    {names::kMapNestZone, Kind::Infestation, {}},
    {names::kMapAmbushCamp, Kind::AmbushCamp, {}},
    {names::kMapBunker, Kind::Bunker, {}},
    {names::kMapHistoricalMarker, Kind::HistoricalMarker, "Historical marker"},
    {names::kMapFuelSupply, Kind::Fuel, "Fuel"},
};

// Map card types that settle the kind, whatever bucket the marker is in.
struct CardKind {
    std::string_view entry;
    Kind kind;
};

constexpr CardKind kCards[] = {
    {names::kRolloverNeroCheckpoint, Kind::Checkpoint},
    {names::kRolloverInfestation, Kind::Infestation},
    {names::kRolloverAmbushCamp, Kind::AmbushCamp},
};
constexpr std::size_t kCheckpointCard = 0;
static_assert(kCards[kCheckpointCard].kind == Kind::Checkpoint);

// Indexed by Kind.
constexpr std::string_view kKindNames[] = {"Story",      "JobGiver",     "CampJob",     "Camp",
                                           "Safehouse",  "Checkpoint",   "ResearchSite", "Infestation",
                                           "AmbushCamp", "Bunker",       "HistoricalMarker", "Fuel"};
static_assert(std::size(kKindNames) == static_cast<std::size_t>(Kind::Fuel) + 1);

// Game thread only.
bool resolved = false;
std::vector<Bucket> buckets;
const UObject* cardEnum = nullptr;
std::optional<std::size_t> cardAt;
std::array<std::optional<std::uint8_t>, std::size(kCards)> cardValues;

bool IsOfClass(const UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

const UObject* EnumOfByte(const sdk::ue::UProperty* property)
{
    return property && IsOfClass(property, names::kByteProperty) ? sdk::ue::EnumOf(property) : nullptr;
}

void Resolve()
{
    if (resolved) {
        return;
    }
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kMiniMapLocationComponent);
    const UObject* locationEnum = EnumOfByte(sdk::reflect::FindProperty(type, names::kLocationType));
    if (!locationEnum) {
        return;
    }
    resolved = true;
    for (const BucketName& name : kBucketNames) {
        if (const auto value = sdk::reflect::EnumValue(locationEnum, name.entry)) {
            buckets.push_back({name.entry, *value, name.kind, name.generic, name.job});
        } else {
            xt::log::Warn("places: EMiniMapLocation has no {}", name.entry);
        }
    }

    cardEnum = EnumOfByte(sdk::reflect::FindProperty(type, names::kRollOverType));
    const std::array cardPath{names::kRollOverType};
    cardAt = sdk::reflect::PathOffset(type, cardPath, names::kByteProperty);
    for (std::size_t i = 0; i < std::size(kCards); ++i) {
        cardValues[i] = sdk::reflect::EnumValue(cardEnum, kCards[i].entry);
        if (!cardValues[i]) {
            xt::log::Warn("places: EMapRolloverType has no {}", kCards[i].entry);
        }
    }
    if (!cardEnum || !cardAt) {
        xt::log::Warn("places: no RollOverType, markers keep the kind of their bucket");
    }
}

bool IsComponent(const UObject* component)
{
    return sdk::engine::IsLive(component) &&
           sdk::reflect::IsA(component, sdk::reflect::FindClass(names::kMiniMapLocationComponent));
}

std::optional<std::uint8_t> Card(const UObject* component)
{
    if (!cardEnum || !cardAt || !IsComponent(component)) {
        return std::nullopt;
    }
    return sdk::ue::Read<std::uint8_t>(component, *cardAt);
}

std::string CardName(std::uint8_t value)
{
    const std::int32_t count = sdk::ue::EnumCountOf(cardEnum);
    for (std::int32_t i = 0; i < count; ++i) {
        const sdk::ue::EnumEntry item = sdk::ue::EnumEntryOf(cardEnum, i);
        if (item.value == value) {
            std::string name = sdk::engine::NameToString(item.name);
            const std::size_t scope = name.rfind("::");
            return scope == std::string::npos ? name : name.substr(scope + 2);
        }
    }
    return std::to_string(value);
}

}

std::span<const Bucket> Buckets()
{
    Resolve();
    return buckets;
}

Kind KindOf(const Bucket& bucket, const UObject* component)
{
    const auto card = Card(component);
    if (!card || bucket.kind == Kind::Story || bucket.kind == Kind::JobGiver) {
        return bucket.kind;
    }
    for (std::size_t i = 0; i < std::size(kCards); ++i) {
        if (cardValues[i] == *card) {
            return kCards[i].kind;
        }
    }
    // NERO research sites share the checkpoint bucket but not its map card.
    if (bucket.kind == Kind::Checkpoint && cardValues[kCheckpointCard]) {
        return Kind::ResearchSite;
    }
    return bucket.kind;
}

// The actor works out PlayerFastTravelTransform in world space from its PlayerSpawnTransform.
// GetPlayerFastTravelLocation returns the relative spot, so it is not used. NERO checkpoint markers sit on a subclass
// of this actor too, so they land here even though the game never fast travels to them.
std::optional<FVector> FastTravelSpot(const UObject* component, const FVector& marker, const char*& why)
{
    // The actor makes the marker component in its constructor, so the component's outer is the actor.
    const UObject* owner = sdk::engine::IsLive(component) ? sdk::ue::OuterOf(component) : nullptr;
    if (!sdk::engine::IsLive(owner) ||
        !sdk::reflect::IsA(owner, sdk::reflect::FindClass(names::kMapLocationFastTravelActor))) {
        why = "is not a fast travel spot";
        return std::nullopt;
    }
    const auto offset = sdk::reflect::PathOffset(sdk::ue::ClassOf(owner), sdk::symbols::kPlayerFastTravelSpot,
                                                 names::kStructProperty);
    if (!offset) {
        why = "has no PlayerFastTravelTransform in this game build";
        return std::nullopt;
    }
    const auto spot = sdk::ue::Read<FVector>(owner, *offset);
    const float dx = spot.x - marker.x;
    const float dy = spot.y - marker.y;
    // Not yet worked out by the actor, or a bad read.
    if (!std::isfinite(spot.z) || !(dx * dx + dy * dy <= kMaxSpotDistance * kMaxSpotDistance)) {
        why = "has a fast travel spot too far from it";
        return std::nullopt;
    }
    return spot;
}

std::string Describe(const UObject* component)
{
    if (!IsComponent(component)) {
        return "no component";
    }
    const auto card = Card(component);
    const UObject* owner = sdk::ue::OuterOf(component);
    return std::format("card {}, owner {}", card ? CardName(*card) : std::string("unknown"),
                       sdk::engine::IsLive(owner) ? sdk::engine::ObjectName(sdk::ue::ClassOf(owner))
                                                  : std::string("none"));
}

std::string_view KindName(Kind kind)
{
    return kKindNames[static_cast<std::size_t>(kind)];
}

}
