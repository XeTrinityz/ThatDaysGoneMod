#include "game/items_loot.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace tdgm::game::items_loot {
using namespace items_kit;

namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// What the Supplies tab groups medical items under.
constexpr std::string_view kMedTypes[] = {names::kCraftComponentTypeHealth, names::kCraftComponentTypeCocktail};
// Whiskey and the like are components sold for credits, not crafting materials.
constexpr std::string_view kValuableTypes[] = {names::kCraftComponentTypeValuable};
// The suppressors are components with no loot slot until held.
constexpr std::string_view kSuppressorTypes[] = {names::kCraftComponentTypeGunAccessory};
// The plant groups the Materials tab sums into one entry each.
constexpr std::string_view kPlantTypes[] = {names::kCraftComponentTypeHerb, names::kCraftComponentTypeBerry,
                                            names::kCraftComponentTypeMushroom};
// Single entries the Materials tab shows that are not crafting components.
constexpr std::string_view kTabPlants[] = {names::kConsumableIdWaterHemlock, names::kConsumableIdCedarSapling,
                                           names::kUtilityIdPolystyrene};
// The tab's Herb, Berry and Mushroom entries sum the named kinds only. The plain item of each group is hidden, but it
// still uses up the group's room, so it is never added.
constexpr std::string_view kPlainPlants[] = {names::kConsumableIdHerb, names::kConsumableIdBerry,
                                             names::kConsumableIdMushroom};

// Adds as much of the item as fits, the way a pickup does. A held item fills its own slot. One not held yet takes a
// free slot. True when any was added.
bool TopUp(UObject* inventory, UObject* item, const char* kind)
{
    const std::int32_t room = Room(inventory, item).value_or(0);
    const std::int32_t before = ItemCount(inventory, item).value_or(-1);
    if (room > 0) {
        AddItem(inventory, item, room);
    }
    const std::int32_t after = ItemCount(inventory, item).value_or(-1);
    xt::log::Info("refill {}: {} {} -> {}, room {}", kind, ItemName(item), before, after, room);
    return after > before;
}

}

const char* MissingMeds()
{
    const bool found = HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kAddItemQuery) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kAddItem) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kGetItemCount) &&
                       HasFunction(names::kInventoryItemManager, names::kGetInventoryItemManager) &&
                       HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) &&
                       HasPath(names::kInventoryItem, sdk::symbols::kItemKeyName, names::kNameProperty) &&
                       HasProperty(names::kInventoryItem, names::kCraftComponent) &&
                       Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeConsumable) &&
                       HasLearnedRecipes();
    return found ? nullptr : "Needs InventoryItem.CraftComponent. Not found in this game build.";
}

const char* MissingMaterials()
{
    const bool found = HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kLootStorage) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kAddItemQuery) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kAddItem) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kRemoveItem) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kGetItemCount) &&
                       HasProperty(names::kInventoryLootStorage, names::kSlots) &&
                       HasFunction(names::kInventorySlot, names::kGetInventoryItem) &&
                       HasPath(names::kInventoryItem, sdk::symbols::kItemBaseType, names::kByteProperty) &&
                       HasPath(names::kInventoryItem, sdk::symbols::kItemKeyName, names::kNameProperty) &&
                       HasProperty(names::kInventoryItem, names::kCraftComponent) &&
                       Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeCraftComponent) &&
                       Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeConsumable) &&
                       Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeUtility);
    return found ? nullptr : "Needs InventoryLootStorage.Slots. Not found in this game build.";
}

// The bandages, medkits and cocktails the Supplies tab shows, when the player holds some or a learned recipe makes
// them. Plants are consumables too, but they belong to Materials.
std::optional<std::vector<UObject*>> MedItems(UObject* inventory)
{
    const auto consumables = ItemsOfType(names::kBaseTypeConsumable);
    const auto learned = LearnedCraftItems(inventory);
    if (!consumables || !learned) {
        return std::nullopt;
    }
    std::vector<UObject*> items;
    for (UObject* item : *consumables) {
        if (!LinksTo(item, kMedTypes) || Named(item, kHiddenConsumables)) {
            continue;
        }
        const bool held = ItemCount(inventory, item).value_or(0) > 0;
        if (held || std::ranges::find(*learned, item) != learned->end()) {
            items.push_back(item);
        }
    }
    return items;
}

// The 25 entries of the Materials tab: the crafting components in loot slots, the three suppressors, every named kind
// of the three plant groups, and the single plants and polystyrene the tab lists. A component type item is never one
// of them. Adding one takes over the slot of an item that links to it, which is how an early refill broke a save.
std::optional<std::vector<UObject*>> MaterialItems(UObject* inventory)
{
    UObject* storage = sdk::call::CallGetter(inventory, names::kLootStorage);
    const auto slots = storage ? sdk::reflect::ReadArray(storage, names::kSlots) : std::nullopt;
    const auto components = ItemsOfType(names::kBaseTypeCraftComponent);
    const auto consumables = ItemsOfType(names::kBaseTypeConsumable);
    const auto utilities = ItemsOfType(names::kBaseTypeUtility);
    const auto component = Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeCraftComponent);
    if (!slots || !components || !consumables || !utilities || !component) {
        return std::nullopt;
    }
    std::vector<UObject*> items;
    // Collected first, because adding to the inventory can change the array the view reads.
    for (std::int32_t i = 0; i < slots->count; ++i) {
        UObject* slot = slots->ObjectAt(i);
        UObject* item = slot ? sdk::call::CallGetter(slot, names::kGetInventoryItem) : nullptr;
        if (item && ReadByte(item, names::kInventoryItem, sdk::symbols::kItemBaseType) == component &&
            !LinksTo(item, kValuableTypes)) {
            items.push_back(item);
        }
    }
    for (UObject* item : *components) {
        if (LinksTo(item, kSuppressorTypes) && std::ranges::find(items, item) == items.end()) {
            items.push_back(item);
        }
    }
    for (const auto* list : {&*consumables, &*utilities}) {
        for (UObject* item : *list) {
            if (Named(item, kTabPlants) || (LinksTo(item, kPlantTypes) && !Named(item, kPlainPlants))) {
                items.push_back(item);
            }
        }
    }
    return items;
}

std::optional<int> RefillMeds(UObject* inventory)
{
    const auto items = MedItems(inventory);
    if (!items) {
        return std::nullopt;
    }
    int filled = 0;
    for (UObject* item : *items) {
        if (TopUp(inventory, item, "meds")) {
            ++filled;
        }
    }
    return filled;
}

std::optional<int> RefillMaterials(UObject* inventory)
{
    const auto items = MaterialItems(inventory);
    if (!items) {
        return std::nullopt;
    }
    int filled = 0;
    for (UObject* item : *items) {
        if (TopUp(inventory, item, "materials")) {
            ++filled;
        }
    }
    return filled;
}

}
