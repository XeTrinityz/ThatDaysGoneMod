#include "game/items_kit.h"

#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <cstddef>

namespace tdgm::game::items_kit {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// More than any carry limit. The query says how much of it fits.
constexpr std::int32_t kFill = 999;
// An item carries a handful of tags. More than this means the array header was not read right.
constexpr std::int32_t kMaxItemTags = 64;
// Items of one base type number well under this. The item manager returns null past the last one.
constexpr int kItemsPerType = 256;

// A pointer to a field of the object, or null when the object is not of the class or the class has no such field.
const std::byte* Field(const UObject* object, std::string_view className, std::span<const std::string_view> path,
                       std::string_view propertyClass)
{
    sdk::ue::UClass* type = sdk::reflect::FindClass(className);
    if (!object || !type || !sdk::reflect::IsA(object, type)) {
        return nullptr;
    }
    const auto at = sdk::reflect::PathOffset(type, path, propertyClass);
    return at ? reinterpret_cast<const std::byte*>(object) + *at : nullptr;
}

// The tag container field, or null when its size is not the one the layout in offsets.h was read from.
const sdk::ue::UProperty* TagContainer()
{
    const sdk::ue::UProperty* field =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kInventoryItem), names::kItemTagContainer);
    const bool fits = field &&
                      sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), names::kStructProperty) &&
                      sdk::ue::ElementSizeOf(field) == static_cast<std::int32_t>(sdk::offsets::kTagContainerSize);
    return fits ? field : nullptr;
}

}

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasProperty(std::string_view className, std::string_view property)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(className), property) != nullptr;
}

bool HasPath(std::string_view className, std::span<const std::string_view> path, std::string_view propertyClass)
{
    return sdk::reflect::PathOffset(sdk::reflect::FindClass(className), path, propertyClass).has_value();
}

std::optional<std::uint8_t> Entry(std::string_view className, std::string_view property, std::string_view entry)
{
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(sdk::reflect::FindClass(className), property);
    return field ? sdk::reflect::EnumValue(sdk::ue::EnumOf(field), entry) : std::nullopt;
}

std::optional<std::uint8_t> ReadByte(const UObject* object, std::string_view className,
                                     std::span<const std::string_view> path)
{
    const std::byte* field = Field(object, className, path, names::kByteProperty);
    return field ? std::optional(sdk::ue::Read<std::uint8_t>(field, 0)) : std::nullopt;
}

std::optional<sdk::ue::FName> ReadName(const UObject* object, std::string_view className,
                                       std::span<const std::string_view> path)
{
    const std::byte* field = Field(object, className, path, names::kNameProperty);
    return field ? std::optional(sdk::ue::Read<sdk::ue::FName>(field, 0)) : std::nullopt;
}

std::string ItemName(const UObject* item)
{
    const auto key = ReadName(item, names::kInventoryItem, sdk::symbols::kItemKeyName);
    return key ? sdk::engine::NameToString(*key) : sdk::engine::ObjectName(item);
}

bool Named(const UObject* item, std::span<const std::string_view> keys)
{
    const auto key = ReadName(item, names::kInventoryItem, sdk::symbols::kItemKeyName);
    return key && std::ranges::any_of(keys, [&](std::string_view text) { return sdk::engine::NameEquals(*key, text); });
}

bool LinksTo(const UObject* item, std::span<const std::string_view> keys)
{
    const UObject* link = item ? sdk::reflect::ReadObject(item, names::kCraftComponent) : nullptr;
    return link && Named(link, keys);
}

namespace {

// The first tag of the item's ItemTagContainer that passes the test.
template <typename Test> std::optional<sdk::ue::FName> FirstTag(const UObject* item, Test&& test)
{
    const sdk::ue::UProperty* field = TagContainer();
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kInventoryItem);
    if (!item || !field || !type || !sdk::reflect::IsA(item, type)) {
        return std::nullopt;
    }
    const std::byte* array =
        reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(field) + sdk::offsets::kTagContainerTags;
    const auto* data = sdk::ue::Read<const std::byte*>(array, 0);
    const auto count = sdk::ue::Read<std::int32_t>(array, sizeof(void*));
    if (!data || count <= 0 || count > kMaxItemTags) {
        return std::nullopt;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        const auto at = static_cast<std::size_t>(i) * sdk::offsets::kGameplayTagSize;
        const auto tag = sdk::ue::Read<sdk::ue::FName>(data, at);
        if (test(tag)) {
            return tag;
        }
    }
    return std::nullopt;
}

}

bool HasTag(const UObject* item, std::string_view tag)
{
    return FirstTag(item, [&](sdk::ue::FName name) { return sdk::engine::NameEquals(name, tag); }).has_value();
}

std::optional<sdk::ue::FName> TagWith(const UObject* item, std::string_view prefix)
{
    return FirstTag(item, [&](sdk::ue::FName name) { return sdk::engine::NameStartsWith(name, prefix); });
}

bool HasItemTags()
{
    return TagContainer() != nullptr;
}

UObject* Inventory()
{
    return sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
}

UObject* ItemManager()
{
    // GetInventoryItemManager is static, so it is called on the class default object.
    return sdk::call::CallGetter(sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kInventoryItemManager)),
                                 names::kGetInventoryItemManager);
}

std::optional<std::vector<UObject*>> ItemsOfType(std::string_view baseTypeEntry)
{
    UObject* manager = ItemManager();
    const auto baseType = Entry(names::kInventoryItem, names::kBaseType, baseTypeEntry);
    if (!manager || !baseType) {
        return std::nullopt;
    }
    std::vector<UObject*> items;
    for (int index = 0; index < kItemsPerType; ++index) {
        sdk::call::Params find(
            sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kFindItemByInventoryTypeAndIndex));
        if (!find.SetByte(names::kType, *baseType) || !find.SetInt(names::kIndex, index) ||
            !sdk::call::Invoke(manager, find)) {
            return std::nullopt;
        }
        if (UObject* item = find.GetUObject(names::kReturnValue)) {
            items.push_back(item);
        }
    }
    return items;
}

namespace {

// InventoryItem.WeaponPartLinkItem. The part is null until the game looks it up.
struct PartLink {
    std::uint32_t key;
    UObject* part;
};

// A suppressor's material item stands for a weapon part, and the inventory holds the part. The game's count and
// remove take the item as given and find nothing. Its add query follows the link and fills it in.
UObject* StoredAs(UObject* inventory, UObject* item)
{
    const sdk::ue::UProperty* property =
        item ? sdk::reflect::FindProperty(sdk::ue::ClassOf(item), names::kWeaponPartLinkItem) : nullptr;
    if (!property || sdk::ue::ElementSizeOf(property) != sizeof(PartLink)) {
        return item;
    }
    const auto* link =
        reinterpret_cast<const PartLink*>(reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(property));
    if (link->key == 0) {
        return item;
    }
    if (!link->part) {
        Room(inventory, item);
    }
    return link->part ? link->part : item;
}

}

std::optional<std::int32_t> ItemCount(UObject* inventory, UObject* item)
{
    item = StoredAs(inventory, item);
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kGetItemCount));
    if (!params.SetUObject(names::kItem, item) || !sdk::call::Invoke(inventory, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

bool AddItem(UObject* inventory, UObject* item, std::int32_t count)
{
    sdk::call::Params add(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kAddItem));
    return add.SetUObject(names::kItem, item) && add.SetInt(names::kItemCount, count) &&
           sdk::call::Invoke(inventory, add);
}

bool RemoveItem(UObject* inventory, UObject* item, std::int32_t count)
{
    item = StoredAs(inventory, item);
    sdk::call::Params remove(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kRemoveItem));
    return remove.SetUObject(names::kItem, item) && remove.SetInt(names::kItemCount, count) &&
           sdk::call::Invoke(inventory, remove);
}

std::optional<std::int32_t> Room(UObject* inventory, UObject* item)
{
    sdk::call::Params query(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kAddItemQuery));
    if (!query.SetUObject(names::kItem, item) || !query.SetInt(names::kItemCount, kFill) ||
        !sdk::call::Invoke(inventory, query)) {
        return std::nullopt;
    }
    return query.GetInt(names::kOutCountAdded);
}

std::optional<std::int32_t> AmmoCall(UObject* inventory, std::string_view function, std::uint8_t ammo)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), function));
    if (!params.SetByte(names::kAmmoID, ammo) || !sdk::call::Invoke(inventory, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

bool SetAmmo(UObject* inventory, std::uint8_t ammo, std::int32_t count)
{
    sdk::call::Params set(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kSetAmmoCount));
    return set.SetByte(names::kAmmoID, ammo) && set.SetInt(names::kItemCount, count) &&
           sdk::call::Invoke(inventory, set);
}

bool HasLearnedRecipes()
{
    return HasFunction(names::kPlayerInventoryComponent, names::kRecipeStorage) &&
           HasFunction(names::kInventoryRecipeStorage, names::kIsRecipeDiscovered) &&
           HasFunction(names::kInventoryItemRecipe, names::kGetRecipeID) &&
           HasProperty(names::kInventoryItemRecipe, names::kCraftItem) &&
           HasFunction(names::kInventoryItemManager, names::kGetInventoryItemManager) &&
           HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) &&
           Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeRecipe);
}

std::optional<std::vector<UObject*>> LearnedCraftItems(UObject* inventory)
{
    UObject* storage = sdk::call::CallGetter(inventory, names::kRecipeStorage);
    const auto recipes = ItemsOfType(names::kBaseTypeRecipe);
    if (!storage || !recipes) {
        return std::nullopt;
    }
    std::vector<UObject*> items;
    for (UObject* recipe : *recipes) {
        sdk::call::Params id(sdk::reflect::FindFunction(sdk::ue::ClassOf(recipe), names::kGetRecipeID));
        const auto recipeId = sdk::call::Invoke(recipe, id) ? id.GetByte(names::kReturnValue) : std::nullopt;
        sdk::call::Params known(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kIsRecipeDiscovered));
        if (!recipeId || !known.SetByte(names::kRecipeID, *recipeId) || !sdk::call::Invoke(storage, known) ||
            !known.GetBool(names::kReturnValue).value_or(false)) {
            continue;
        }
        if (UObject* item = sdk::reflect::ReadObject(recipe, names::kCraftItem)) {
            items.push_back(item);
        }
    }
    return items;
}

}
