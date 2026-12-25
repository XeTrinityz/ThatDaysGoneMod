#include "game/items.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "game/items_loot.h"
#include "game/items_sets.h"
#include "game/progress.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <cstdint>
#include <initializer_list>
#include <optional>

namespace tdgm::game::items {
using namespace items_kit;

namespace {

namespace names = sdk::names;
using sdk::ue::UObject;
using items_sets::KindName;

// Sets each ammo of the kind to its maximum. A thrown item at none is added as its weapon item instead, the way
// crafting adds it. That also puts it in the item wheel, and the add stops at the carry limit. A set count reaches a
// thrown item only while it sits in the wheel.
std::optional<int> RefillCounts(UObject* inventory, Kind kind)
{
    const auto set = items_sets::Build(inventory, kind);
    if (!set) {
        return std::nullopt;
    }
    int filled = 0;
    for (const items_sets::Target& target : set->targets) {
        const auto most = AmmoCall(inventory, names::kGetAmmoMaxCount, target.ammo);
        const auto held = AmmoCall(inventory, names::kGetAmmoCount, target.ammo);
        // Ammo the player cannot carry has no maximum.
        if (!most || !held || *most <= 0 || *held >= *most) {
            continue;
        }
        const bool add = kind != Kind::Ammo && *held <= 0;
        if (add) {
            AddItem(inventory, target.item, *most - *held);
        } else if (!SetAmmo(inventory, target.ammo, *most)) {
            continue;
        }
        // A weapon whose blueprint is not loaded yet is added once it loads, so the count can rise a moment later.
        const std::int32_t after = AmmoCall(inventory, names::kGetAmmoCount, target.ammo).value_or(*held);
        xt::log::Info("refill {}: {} {} -> {} of {}{}", KindName(kind), ItemName(target.item), *held, after, *most,
                        add ? ", added" : "");
        if (after > *held) {
            ++filled;
        }
    }
    return filled;
}

std::optional<int> RefillKind(UObject* inventory, Kind kind)
{
    switch (kind) {
    case Kind::Meds:
        return items_loot::RefillMeds(inventory);
    case Kind::Materials:
        return items_loot::RefillMaterials(inventory);
    default:
        return RefillCounts(inventory, kind);
    }
}

const char* MissingFor(Kind kind)
{
    switch (kind) {
    case Kind::Ammo:
        return MissingAmmo();
    case Kind::Meds:
        return items_loot::MissingMeds();
    case Kind::Materials:
        return items_loot::MissingMaterials();
    default:
        return MissingThrown();
    }
}

bool HasAmmoCounts()
{
    return HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
           HasFunction(names::kPlayerInventoryComponent, names::kGetAmmoCount) &&
           HasFunction(names::kPlayerInventoryComponent, names::kGetAmmoMaxCount) &&
           HasFunction(names::kPlayerInventoryComponent, names::kSetAmmoCount) &&
           HasFunction(names::kInventoryItemManager, names::kGetInventoryItemManager) &&
           HasFunction(names::kInventoryItemManager, names::kGetAmmoItem) &&
           HasPath(names::kInventoryItemAmmo, sdk::symbols::kAmmoWeaponType, names::kByteProperty) &&
           items_sets::HasWeaponTypes();
}

}

const char* MissingAmmo()
{
    return HasAmmoCounts() ? nullptr : "Needs InventoryItemManager.GetAmmoItem. Not found in this game build.";
}

const char* MissingThrown()
{
    const bool found = HasAmmoCounts() && HasItemTags() &&
                       HasFunction(names::kPlayerInventoryComponent, names::kAddItem) &&
                       HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) &&
                       Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeWeapon) &&
                       HasPath(names::kInventoryItem, sdk::symbols::kItemKeyName, names::kNameProperty) &&
                       HasPath(names::kInventoryWeaponItem, sdk::symbols::kWeaponItemType, names::kByteProperty) &&
                       HasPath(names::kInventoryWeaponItem, sdk::symbols::kWeaponItemAmmo, names::kByteProperty);
    return found ? nullptr : "Needs InventoryItem.ItemTagContainer. Not found in this game build.";
}

const char* MissingMeds()
{
    return items_loot::MissingMeds();
}

const char* MissingMaterials()
{
    return items_loot::MissingMaterials();
}

const char* MissingAny()
{
    const char* ammo = MissingAmmo();
    return ammo && MissingThrown() && MissingMeds() && MissingMaterials() ? ammo : nullptr;
}

std::optional<int> Refill(Kind kind)
{
    UObject* inventory = Inventory();
    if (!inventory) {
        xt::log::Info("refill {}: no inventory yet", KindName(kind));
        return std::nullopt;
    }
    const auto filled = RefillKind(inventory, kind);
    xt::log::Info("refill {}: topped up {}", KindName(kind), filled.value_or(-1));
    return filled;
}

std::optional<int> RefillAll()
{
    UObject* inventory = Inventory();
    if (!inventory) {
        xt::log::Info("refill all: no inventory yet");
        return std::nullopt;
    }
    std::optional<int> total;
    for (Kind kind : {Kind::Ammo, Kind::Throwables, Kind::Distractions, Kind::Traps, Kind::Meds, Kind::Materials}) {
        if (MissingFor(kind)) {
            continue;
        }
        if (const auto filled = RefillKind(inventory, kind)) {
            total = total.value_or(0) + *filled;
        }
    }
    if (!progress::MissingScrap()) {
        const auto before = progress::Scrap();
        progress::FillScrap();
        const auto after = progress::Scrap();
        if (before && after && after->value > before->value) {
            total = total.value_or(0) + 1;
        }
    }
    xt::log::Info("refill all: topped up {}", total.value_or(-1));
    return total;
}

}
