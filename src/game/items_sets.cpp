#include "game/items_sets.h"

#include "game/items_kit.h"
#include "game/items_loot.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace tdgm::game::items_sets {
using namespace items_kit;

namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Ammo IDs are bytes. ID 0 is the empty entry, and the item manager returns null past the last one.
constexpr int kAmmoIdCount = 256;
constexpr int kFirstAmmoId = 1;
constexpr std::size_t kKindCount = 6;

// Weapon types whose ammo Refill Ammo fills. Ammo of any other type is left alone.
constexpr std::string_view kGunTypes[] = {
    names::kWeaponTypePistol,  names::kWeaponTypeRifle,         names::kWeaponTypeAssault,
    names::kWeaponTypeSniper,  names::kWeaponTypeShotgun,       names::kWeaponTypeHeavyMachineGun,
    names::kWeaponTypeSubMachineGun, names::kWeaponTypeSpecial, names::kWeaponTypeCrossbow,
};

// Weapon items a refill never adds. Some end up in the player's hands, the lanterns take the sidearm slot, the rest
// are debug flares and creature attacks.
constexpr std::string_view kNeverAdd[] = {
    names::kWeaponIdGasCan,         names::kWeaponIdOxygenTank,
    names::kWeaponIdBearTrap,       names::kWeaponIdFlare,
    names::kWeaponIdNoCollisionFlare, names::kWeaponIdDroppableFlare,
    names::kWeaponIdFlareWithMap,   names::kWeaponIdBursterBurst,
    names::kWeaponIdScreamerScream, names::kWeaponIdLantern,
    names::kWeaponIdLanternWithPistol,
};

struct WeaponTypes {
    std::uint8_t rock;
    std::vector<std::uint8_t> guns;
};

std::optional<WeaponTypes> LoadWeaponTypes()
{
    const auto type = [](std::string_view entry) {
        return Entry(names::kInventoryItemAmmo, names::kWeaponType, entry);
    };
    const auto rock = type(names::kWeaponTypeRock);
    if (!rock) {
        return std::nullopt;
    }
    WeaponTypes types{*rock, {}};
    for (std::string_view gun : kGunTypes) {
        const auto value = type(gun);
        if (!value) {
            return std::nullopt;
        }
        types.guns.push_back(*value);
    }
    return types;
}

// The item wheel puts a weapon item in the section its WeaponWheelTag names. The game copies that tag from the
// weapon table into the item's tag container when it builds the item.
std::string_view WheelTag(Kind kind)
{
    switch (kind) {
    case Kind::Throwables:
        return names::kWheelTagThrow;
    case Kind::Distractions:
        return names::kWheelTagBait;
    case Kind::Traps:
        return names::kWheelTagTrap;
    default:
        return {};
    }
}

bool CountsAmmo(Kind kind)
{
    return kind != Kind::Meds && kind != Kind::Materials;
}

UObject* AmmoItem(UObject* manager, std::uint8_t ammo)
{
    sdk::call::Params find(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kGetAmmoItem));
    if (!find.SetByte(names::kAmmoID, ammo) || !sdk::call::Invoke(manager, find)) {
        return nullptr;
    }
    return find.GetUObject(names::kReturnValue);
}

// Gun and bow ammo, by the weapon type of each ammo item.
std::optional<std::vector<Target>> AmmoTargets(UObject* manager, const WeaponTypes& types)
{
    std::vector<Target> targets;
    for (int id = kFirstAmmoId; id < kAmmoIdCount; ++id) {
        const auto ammo = static_cast<std::uint8_t>(id);
        UObject* item = AmmoItem(manager, ammo);
        const auto type = ReadByte(item, names::kInventoryItemAmmo, sdk::symbols::kAmmoWeaponType);
        if (type && std::ranges::find(types.guns, *type) != types.guns.end()) {
            targets.push_back({item, ammo});
        }
    }
    return targets;
}

// Throwables, distractions and traps are the weapon items whose wheel tag names the section, one per ammo ID. The rock
// is endless in the game already.
std::optional<std::vector<Target>> WheelTargets(Kind kind, const WeaponTypes& types)
{
    const auto weapons = ItemsOfType(names::kBaseTypeWeapon);
    if (!weapons) {
        return std::nullopt;
    }
    std::vector<Target> targets;
    for (UObject* weapon : *weapons) {
        const auto type = ReadByte(weapon, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemType);
        const auto ammo = ReadByte(weapon, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemAmmo);
        if (!type || !ammo || *ammo == 0 || *type == types.rock || !HasTag(weapon, WheelTag(kind)) ||
            Named(weapon, kNeverAdd)) {
            continue;
        }
        if (std::ranges::none_of(targets, [&](const Target& target) { return target.ammo == *ammo; })) {
            targets.push_back({weapon, *ammo});
        }
    }
    return targets;
}

std::optional<std::vector<Target>> Targets(Kind kind)
{
    UObject* manager = ItemManager();
    const auto types = LoadWeaponTypes();
    if (!manager || !types) {
        return std::nullopt;
    }
    return kind == Kind::Ammo ? AmmoTargets(manager, *types) : WheelTargets(kind, *types);
}

// A cached set is kept until the save or the loot slots change.
struct Key {
    UObject* manager = nullptr;
    UObject* inventory = nullptr;
    UObject* loot = nullptr;
    std::int32_t slots = -1;

    bool operator==(const Key&) const = default;
};

struct Cache {
    Key key;
    Set set;
};

// Game thread only.
std::array<std::optional<Cache>, kKindCount> caches;

Key KeyFor(UObject* inventory)
{
    UObject* loot = sdk::call::CallGetter(inventory, names::kLootStorage);
    const auto slots = loot ? sdk::reflect::ReadArray(loot, names::kSlots) : std::nullopt;
    return {ItemManager(), inventory, loot, slots ? slots->count : -1};
}

}

const char* KindName(Kind kind)
{
    switch (kind) {
    case Kind::Ammo:
        return "ammo";
    case Kind::Throwables:
        return "throwables";
    case Kind::Distractions:
        return "distractions";
    case Kind::Traps:
        return "traps";
    case Kind::Meds:
        return "meds";
    case Kind::Materials:
        return "materials";
    }
    return "?";
}

bool HasWeaponTypes()
{
    return LoadWeaponTypes().has_value();
}

std::optional<Set> Build(UObject* inventory, Kind kind)
{
    if (CountsAmmo(kind)) {
        auto targets = Targets(kind);
        return targets ? std::optional(Set{std::move(*targets), {}}) : std::nullopt;
    }
    auto items = kind == Kind::Meds ? items_loot::MedItems(inventory) : items_loot::MaterialItems(inventory);
    return items ? std::optional(Set{{}, std::move(*items)}) : std::nullopt;
}

const Set* Cached(UObject* inventory, Kind kind)
{
    auto& cache = caches[static_cast<std::size_t>(kind)];
    const Key key = KeyFor(inventory);
    if (cache && cache->key == key) {
        return &cache->set;
    }
    cache.reset();
    // An empty set isn't kept. One built before the save's items are known would stay empty, and Meds would read 0 / 0
    // while Refill, which builds its own, finds them.
    if (auto set = Build(inventory, kind); set && !(set->targets.empty() && set->items.empty())) {
        cache = Cache{key, std::move(*set)};
    }
    return cache ? &cache->set : nullptr;
}

std::optional<readout::Value> Held(Kind kind)
{
    UObject* inventory = Inventory();
    const Set* set = inventory ? Cached(inventory, kind) : nullptr;
    if (!set) {
        return std::nullopt;
    }
    readout::Value total{0, 0};
    for (const Target& target : set->targets) {
        total.value += AmmoCall(inventory, names::kGetAmmoCount, target.ammo).value_or(0);
        *total.max += std::max(AmmoCall(inventory, names::kGetAmmoMaxCount, target.ammo).value_or(0), 0);
    }
    for (UObject* item : set->items) {
        const std::int32_t held = ItemCount(inventory, item).value_or(0);
        total.value += held;
        *total.max += held + std::max(Room(inventory, item).value_or(0), 0);
    }
    return total;
}

}
