#pragma once

#include "sdk/names.h"
#include "sdk/ue.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

// Game thread helpers shared by the item files.
namespace tdgm::game::items_kit {

bool HasFunction(std::string_view className, std::string_view function);
bool HasProperty(std::string_view className, std::string_view property);
bool HasPath(std::string_view className, std::span<const std::string_view> path, std::string_view propertyClass);

// The value of an entry of the enum behind a byte property.
std::optional<std::uint8_t> Entry(std::string_view className, std::string_view property, std::string_view entry);

// Empty when the object is not of the class or the class has no such field.
std::optional<std::uint8_t> ReadByte(const sdk::ue::UObject* object, std::string_view className,
                                     std::span<const std::string_view> path);
std::optional<sdk::ue::FName> ReadName(const sdk::ue::UObject* object, std::string_view className,
                                       std::span<const std::string_view> path);

// The item's key for the log, or its object name when it has none.
std::string ItemName(const sdk::ue::UObject* item);
// True when the item's key is one of the keys.
bool Named(const sdk::ue::UObject* item, std::span<const std::string_view> keys);

// True when the item's CraftComponent link is an item with one of the keys, such as a component type.
bool LinksTo(const sdk::ue::UObject* item, std::span<const std::string_view> keys);

// True when the item's ItemTagContainer holds the tag. The container's tag array is native, so it is read by layout.
bool HasTag(const sdk::ue::UObject* item, std::string_view tag);
// The first tag in the item's ItemTagContainer that starts with the prefix.
std::optional<sdk::ue::FName> TagWith(const sdk::ue::UObject* item, std::string_view prefix);
// True when HasTag can work in this game build.
bool HasItemTags();

// Health items the Supplies tab never shows, test ones among them. A refill never adds them.
inline constexpr std::string_view kHiddenConsumables[] = {
    sdk::names::kConsumableIdMedkitSmall, sdk::names::kConsumableIdBandageLarge, sdk::names::kConsumableIdTest,
    sdk::names::kConsumableIdHeal,
};

sdk::ue::UObject* Inventory();
sdk::ue::UObject* ItemManager();

// Every item of a base type, by its EInventoryBaseType entry. Empty when a call failed.
std::optional<std::vector<sdk::ue::UObject*>> ItemsOfType(std::string_view baseTypeEntry);

std::optional<std::int32_t> ItemCount(sdk::ue::UObject* inventory, sdk::ue::UObject* item);
// The inventory's own add, as a pickup or a craft uses. It stops at the carry limit.
bool AddItem(sdk::ue::UObject* inventory, sdk::ue::UObject* item, std::int32_t count);
bool RemoveItem(sdk::ue::UObject* inventory, sdk::ue::UObject* item, std::int32_t count);
// How many more of the item fit, as the game's own query says. It counts the item's own slots and any slot whose item
// links to it. With neither, it counts a free slot.
std::optional<std::int32_t> Room(sdk::ue::UObject* inventory, sdk::ue::UObject* item);

// Calls GetAmmoCount or GetAmmoMaxCount for one ammo ID.
std::optional<std::int32_t> AmmoCall(sdk::ue::UObject* inventory, std::string_view function, std::uint8_t ammo);
// Sets the player's count of the ammo. It reaches thrown items only while they sit in the item wheel.
bool SetAmmo(sdk::ue::UObject* inventory, std::uint8_t ammo, std::int32_t count);

// True when LearnedCraftItems can work in this game build.
bool HasLearnedRecipes();
// What every recipe the player has learned makes. Empty when a lookup failed.
std::optional<std::vector<sdk::ue::UObject*>> LearnedCraftItems(sdk::ue::UObject* inventory);

}
