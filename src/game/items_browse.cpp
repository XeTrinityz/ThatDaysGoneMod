#include "game/items_browse.h"

#include "xt/core/log.h"
#include "game/item_icons.h"
#include "game/items_catalogue.h"
#include "game/items_kit.h"
#include "game/items_sets.h"
#include "game/text.h"
#include "game/weapons_locker.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <array>
#include <format>
#include <optional>
#include <unordered_set>

namespace tdgm::game::items_browse {
namespace {

namespace names = sdk::names;
using namespace items_kit;
using items_catalogue::Item;
using sdk::ue::UObject;

constexpr std::size_t kKindCount = 7;


struct Catalogue {
    const UObject* manager = nullptr;
    const UObject* inventory = nullptr;
    std::vector<Item> items;
};

// Built once per loaded save. Reading names calls into the game, so it is not done on every refresh.
std::array<std::optional<Catalogue>, kKindCount> catalogues;


const std::vector<Item>* Items(Kind kind, UObject* inventory)
{
    const UObject* manager = ItemManager();
    if (!manager || !inventory) {
        return nullptr;
    }
    auto& cache = catalogues[static_cast<std::size_t>(kind)];
    if (cache && cache->manager == manager && cache->inventory == inventory) {
        return &cache->items;
    }
    auto items = items_catalogue::Build(kind, inventory);
    if (!items) {
        cache.reset();
        return nullptr;
    }
    // Sections keep their order. Names sort inside each.
    std::ranges::sort(*items, [](const Item& a, const Item& b) {
        return a.group != b.group ? a.group < b.group : a.label < b.label;
    });
    xt::log::Info("items browse: {} items for kind {}", items->size(), static_cast<int>(kind));
    for (const Item& item : *items) {
        xt::log::Info("items browse: kind {} {} \"{}\" {}", static_cast<int>(kind), item.key, item.label,
                        item.section);
    }
    cache = Catalogue{manager, inventory, std::move(*items)};
    return &cache->items;
}

const Item* Find(Kind kind, UObject* inventory, std::string_view key)
{
    const auto* items = Items(kind, inventory);
    if (!items) {
        return nullptr;
    }
    const auto at = std::ranges::find(*items, key, &Item::key);
    return at == items->end() ? nullptr : &*at;
}

struct Held {
    std::int32_t count = 0;
    // Set when the item has a carry limit worth showing.
    std::optional<std::int32_t> max;
    bool inLocker = false;
};

Held HeldOf(UObject* inventory, const Item& item, const std::unordered_set<const UObject*>* locker)
{
    if (item.ammo) {
        return {AmmoCall(inventory, names::kGetAmmoCount, *item.ammo).value_or(0),
                AmmoCall(inventory, names::kGetAmmoMaxCount, *item.ammo)};
    }
    Held held{ItemCount(inventory, item.item).value_or(0)};
    held.inLocker = item.gun && locker && locker->contains(item.item);
    return held;
}

bool Owned(const Held& held)
{
    return held.count > 0 || held.inLocker;
}

std::string ValueOf(const Item& item, const Held& held)
{
    if (item.gun) {
        return held.inLocker ? "In Locker" : (held.count > 0 ? "In Hand" : "");
    }
    return held.max ? std::format("{} / {}", held.count, *held.max) : std::to_string(held.count);
}

bool Shows(Show show, const Held& held)
{
    return show == Show::All || (show == Show::Owned) == Owned(held);
}

std::optional<std::unordered_set<const UObject*>> LockerFor(Kind kind)
{
    return kind == Kind::Weapons ? weapons_locker::Contents() : std::nullopt;
}

// Removes the melee weapon Deacon holds, apart from the boot knife, so a new one can take its place. False when one
// is held and could not be removed.
bool DropMelee(UObject* inventory)
{
    const auto melee = Entry(names::kInventoryWeaponItem, names::kWeaponType, names::kWeaponTypeMelee);
    const auto weapons = melee ? ItemsOfType(names::kBaseTypeWeapon) : std::nullopt;
    if (!weapons) {
        return false;
    }
    for (UObject* weapon : *weapons) {
        if (ReadByte(weapon, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemType) != melee ||
            Named(weapon, names::kBootKnives)) {
            continue;
        }
        const std::int32_t held = ItemCount(inventory, weapon).value_or(0);
        if (held > 0) {
            if (!RemoveItem(inventory, weapon, held)) {
                return false;
            }
            xt::log::Info("items browse: dropped {} for a new melee weapon", ItemName(weapon));
        }
    }
    return true;
}

const char* Change(UObject* inventory, const Item& item, std::int32_t amount, bool give)
{
    if (item.gun) {
        const bool ok = give ? weapons_locker::Add(item.item) : weapons_locker::Remove(item.item);
        return ok ? nullptr : "The game refused it.";
    }
    if (item.ammo) {
        const auto count = AmmoCall(inventory, names::kGetAmmoCount, *item.ammo);
        const auto max = AmmoCall(inventory, names::kGetAmmoMaxCount, *item.ammo);
        if (!count || !max) {
            return "The game refused it.";
        }
        const std::int32_t step = amount > 0 ? amount : *max;
        const std::int32_t target = give ? std::min(*count + step, *max) : std::max(*count - step, 0);
        if (target == *count) {
            return give ? "Already full." : "You have none.";
        }
        if (give && item.thrown && *count <= 0) {
            return AddItem(inventory, item.item, target) ? nullptr : "The game refused it.";
        }
        return SetAmmo(inventory, *item.ammo, target) ? nullptr : "The game refused it.";
    }
    if (give && item.melee && ItemCount(inventory, item.item).value_or(0) <= 0 && !DropMelee(inventory)) {
        return "The game refused it.";
    }
    if (give) {
        const std::int32_t room = Room(inventory, item.item).value_or(0);
        if (room <= 0) {
            return "Already full.";
        }
        return AddItem(inventory, item.item, amount > 0 ? std::min(amount, room) : room) ? nullptr
                                                                                          : "The game refused it.";
    }
    const std::int32_t held = ItemCount(inventory, item.item).value_or(0);
    if (held <= 0) {
        return "You have none.";
    }
    return RemoveItem(inventory, item.item, amount > 0 ? std::min(amount, held) : held) ? nullptr
                                                                                         : "The game refused it.";
}

const char* ChangeOne(Kind kind, std::string_view key, std::int32_t amount, bool give)
{
    UObject* inventory = Inventory();
    const Item* item = inventory ? Find(kind, inventory, key) : nullptr;
    if (!item) {
        return "Not loaded yet.";
    }
    const char* failure = Change(inventory, *item, amount, give);
    if (!failure) {
        xt::log::Info("items browse: {} {}", give ? "gave" : "removed", item->key);
    }
    return failure;
}

progress::Change ChangeShown(Kind kind, Show show, std::int32_t amount, bool give)
{
    UObject* inventory = Inventory();
    const auto* items = inventory ? Items(kind, inventory) : nullptr;
    if (!items) {
        return {progress::Outcome::NotLoaded};
    }
    // Copied, since giving can change what the locker and the inventory hold.
    const auto locker = LockerFor(kind);
    std::vector<const Item*> shown;
    for (const Item& item : *items) {
        if (Shows(show, HeldOf(inventory, item, locker ? &*locker : nullptr))) {
            shown.push_back(&item);
        }
    }
    progress::Change change{progress::Outcome::Nothing};
    for (const Item* item : shown) {
        if (!Change(inventory, *item, amount, give)) {
            xt::log::Info("items browse: {} {}", give ? "gave" : "removed", item->key);
            change.outcome = progress::Outcome::Done;
            ++change.count;
        }
    }
    return change;
}

}

const char* Missing(Kind kind)
{
    const bool base = HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) &&
                      HasFunction(names::kPlayerInventoryComponent, names::kGetItemCount) &&
                      HasFunction(names::kPlayerInventoryComponent, names::kAddItem) &&
                      HasFunction(names::kPlayerInventoryComponent, names::kRemoveItem) && !text::Missing();
    if (!base) {
        return "Items are not in this game version.";
    }
    switch (kind) {
    case Kind::Weapons: return weapons_locker::MissingUnlock();
    case Kind::Ammo: return items::MissingAmmo();
    case Kind::Throwables: return items::MissingThrown();
    case Kind::Supplies:
    case Kind::Materials:
    case Kind::Utility:
    case Kind::Story:
        return HasFunction(names::kPlayerInventoryComponent, names::kIsMissionItem)
                   ? nullptr
                   : "Story items are not in this game version.";
    }
    return nullptr;
}

std::vector<Row> Rows(Kind kind, Show show)
{
    UObject* inventory = Inventory();
    const auto* items = inventory ? Items(kind, inventory) : nullptr;
    if (!items) {
        return {};
    }
    const auto locker = LockerFor(kind);
    std::vector<Row> rows;
    for (const Item& item : *items) {
        const Held held = HeldOf(inventory, item, locker ? &*locker : nullptr);
        if (Shows(show, held)) {
            const item_icons::Picture icon = item_icons::Icon(item.item);
            rows.push_back(
                {item.key, item.label, ValueOf(item, held), item.section, icon.view, icon.aspect, item.condition});
        }
    }
    return rows;
}

const char* Give(Kind kind, std::string_view key, std::int32_t amount)
{
    return ChangeOne(kind, key, amount, true);
}

const char* Remove(Kind kind, std::string_view key, std::int32_t amount)
{
    return ChangeOne(kind, key, amount, false);
}

progress::Change GiveShown(Kind kind, Show show, std::int32_t amount)
{
    return ChangeShown(kind, show, amount, true);
}

progress::Change RemoveShown(Kind kind, Show show, std::int32_t amount)
{
    return ChangeShown(kind, show, amount, false);
}

}
