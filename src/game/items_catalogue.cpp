#include "game/items_catalogue.h"

#include "game/items_kit.h"
#include "game/items_sets.h"
#include "game/text.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <span>
#include <string_view>

namespace tdgm::game::items_catalogue {
namespace {

namespace names = sdk::names;
using namespace items_kit;
using items_browse::Kind;
using sdk::ue::UObject;

struct WeaponSection {
    std::string_view type;
    std::string_view label;
};

// In the order the Weapons tab shows them.
constexpr WeaponSection kWeaponSections[] = {
    {names::kWeaponTypePistol, "Pistols"},           {names::kWeaponTypeSubMachineGun, "SMGs"},
    {names::kWeaponTypeShotgun, "Shotguns"},         {names::kWeaponTypeRifle, "Rifles"},
    {names::kWeaponTypeAssault, "Assault Rifles"},   {names::kWeaponTypeHeavyMachineGun, "Machine Guns"},
    {names::kWeaponTypeSniper, "Sniper Rifles"},     {names::kWeaponTypeCrossbow, "Crossbows"},
    {names::kWeaponTypeSpecial, "Special"},          {names::kWeaponTypeMelee, "Melee"},
};

// The game's five conditions, 1 to 5, from EWeaponRarity. Unique guns have none.
constexpr std::string_view kConditions[] = {names::kRarityDilapidated, names::kRarityCommon, names::kRarityUncommon,
                                            names::kRarityRare, names::kRarityMythicRare};

// The suppressors.
constexpr std::string_view kSingleTypes[] = {names::kCraftComponentTypeGunAccessory};

std::string LabelOf(const UObject* item)
{
    const sdk::ue::UProperty* name =
        item ? sdk::reflect::FindProperty(sdk::ue::ClassOf(item), names::kDisplayName) : nullptr;
    return name ? text::Read(reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(name)) : std::string();
}

bool IsStory(UObject* inventory, UObject* item)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kIsMissionItem));
    return params.SetUObject(names::kItem, item) && sdk::call::Invoke(inventory, params) &&
           params.GetBool(names::kReturnValue).value_or(false);
}

// Adds the item unless it has no name in the game, which marks test and debug items.
void Push(std::vector<Item>& out, Item item)
{
    item.key = ItemName(item.item);
    item.label = LabelOf(item.item);
    if (item.label.empty()) {
        return;
    }
    out.push_back(std::move(item));
}

// The gun's condition from 1 to 5, or 0 when it has none.
int ConditionOf(const UObject* gun)
{
    const sdk::ue::UProperty* rarity = sdk::reflect::FindProperty(sdk::ue::ClassOf(gun), names::kWeaponRarity);
    if (!rarity || !sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(rarity)), names::kByteProperty)) {
        return 0;
    }
    const auto value = sdk::ue::Read<std::uint8_t>(gun, static_cast<std::size_t>(sdk::ue::OffsetOf(rarity)));
    for (std::size_t i = 0; i < std::size(kConditions); ++i) {
        if (sdk::reflect::EnumValue(sdk::ue::EnumOf(rarity), kConditions[i]) == value) {
            return static_cast<int>(i) + 1;
        }
    }
    return 0;
}

std::optional<std::vector<Item>> Weapons()
{
    const auto weapons = ItemsOfType(names::kBaseTypeWeapon);
    if (!weapons) {
        return std::nullopt;
    }
    std::vector<Item> out;
    for (std::size_t group = 0; group < std::size(kWeaponSections); ++group) {
        const WeaponSection& section = kWeaponSections[group];
        const auto type = Entry(names::kInventoryWeaponItem, names::kWeaponType, section.type);
        if (!type) {
            return std::nullopt;
        }
        const bool melee = section.type == names::kWeaponTypeMelee;
        for (UObject* weapon : *weapons) {
            if (ReadByte(weapon, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemType) != type) {
                continue;
            }
            const bool locker = !melee && Named(weapon, names::kPlayerGuns);
            const bool crafted = !melee && Named(weapon, names::kCraftedGuns);
            if (locker || crafted || (melee && Named(weapon, names::kPlayerMelee))) {
                // A crafted gun is held the way a throwable is. The item count stays at 0 and its ammo is the count.
                const auto ammo = crafted ? ReadByte(weapon, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemAmmo)
                                          : std::nullopt;
                const bool counted = ammo && *ammo != 0;
                Push(out, {.item = weapon,
                           .ammo = counted ? ammo : std::nullopt,
                           .gun = locker,
                           .melee = melee,
                           .condition = locker ? ConditionOf(weapon) : 0,
                           .thrown = counted,
                           .group = group,
                           .section = std::string(section.label)});
            }
        }
    }
    return out;
}

std::optional<std::vector<Item>> Counted(UObject* inventory, std::span<const items::Kind> kinds)
{
    std::vector<Item> out;
    for (std::size_t group = 0; group < kinds.size(); ++group) {
        const items::Kind kind = kinds[group];
        const auto set = items_sets::Build(inventory, kind);
        if (!set) {
            return std::nullopt;
        }
        const std::string section = kinds.size() > 1 ? items_sets::KindName(kind) : "";
        for (const items_sets::Target& target : set->targets) {
            Push(out, {.item = target.item,
                       .ammo = target.ammo,
                       .thrown = kind != items::Kind::Ammo,
                       .group = group,
                       .section = section});
        }
    }
    return out;
}

// Items of the base types, story items in or out.
std::optional<std::vector<Item>> OfTypes(UObject* inventory, std::span<const std::string_view> types, bool story)
{
    std::vector<Item> out;
    for (std::string_view type : types) {
        const auto items = ItemsOfType(type);
        if (!items) {
            return std::nullopt;
        }
        for (UObject* item : *items) {
            if (!Named(item, kHiddenConsumables) && IsStory(inventory, item) == story) {
                Push(out, {.item = item, .single = LinksTo(item, kSingleTypes)});
            }
        }
    }
    return out;
}

}

std::optional<std::vector<Item>> Build(Kind kind, UObject* inventory)
{
    constexpr items::Kind kAmmo[] = {items::Kind::Ammo};
    constexpr items::Kind kThrown[] = {items::Kind::Throwables, items::Kind::Distractions, items::Kind::Traps};
    constexpr std::string_view kSupplies[] = {names::kBaseTypeConsumable};
    constexpr std::string_view kMaterials[] = {names::kBaseTypeCraftComponent};
    constexpr std::string_view kUtility[] = {names::kBaseTypeUtility};
    constexpr std::string_view kStory[] = {names::kBaseTypeConsumable, names::kBaseTypeCraftComponent,
                                           names::kBaseTypeUtility};
    switch (kind) {
    case Kind::Weapons: return Weapons();
    case Kind::Ammo: return Counted(inventory, kAmmo);
    case Kind::Throwables: return Counted(inventory, kThrown);
    case Kind::Supplies: return OfTypes(inventory, kSupplies, false);
    case Kind::Materials: return OfTypes(inventory, kMaterials, false);
    case Kind::Utility: return OfTypes(inventory, kUtility, false);
    case Kind::Story: return OfTypes(inventory, kStory, true);
    }
    return std::nullopt;
}

}
