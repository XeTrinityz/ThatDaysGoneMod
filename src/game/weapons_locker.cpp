#include "game/weapons_locker.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace tdgm::game::weapons_locker {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// The locker holds a few dozen guns. More means a bad read.
constexpr std::int32_t kMaxLocker = 512;

// The item manager and its weapon items do not change while a save is loaded.
const UObject* cachedFor = nullptr;
std::vector<UObject*> cached;

const std::vector<UObject*>* Guns()
{
    const UObject* manager = items_kit::ItemManager();
    if (!manager) {
        return nullptr;
    }
    if (manager == cachedFor) {
        return &cached;
    }
    const auto weapons = items_kit::ItemsOfType(names::kBaseTypeWeapon);
    if (!weapons) {
        return nullptr;
    }
    cached.clear();
    for (UObject* weapon : *weapons) {
        if (items_kit::Named(weapon, names::kPlayerGuns)) {
            cached.push_back(weapon);
        }
    }
    cachedFor = manager;
    return &cached;
}

UObject* Locker()
{
    sdk::ue::UClass* statics = sdk::reflect::FindClass(names::kInventoryGameplayStatics);
    sdk::ue::UFunction* function = sdk::reflect::FindFunction(statics, names::kGetPlayerEquipmentStorage);
    UObject* context = items_kit::Inventory();
    if (!function || !context) {
        return nullptr;
    }
    sdk::call::Params params(function);
    if (!params.SetUObject(names::kWorldContextObject, context) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(statics), params)) {
        return nullptr;
    }
    return params.GetUObject(names::kReturnValue);
}

// Every weapon item in the locker. Empty when the storage is not the locker or the array header does not add up.
std::optional<std::unordered_set<const UObject*>> InLocker(const UObject* locker)
{
    if (!sdk::reflect::IsA(locker, sdk::reflect::FindClass(names::kInventoryEquipmentStorage))) {
        return std::nullopt;
    }
    const auto* entries = sdk::ue::Read<const std::byte*>(locker, sdk::offsets::kLockerEntries);
    const auto count = sdk::ue::Read<std::int32_t>(locker, sdk::offsets::kLockerEntries + sizeof(void*));
    if (count < 0 || count > kMaxLocker || (count > 0 && !entries)) {
        return std::nullopt;
    }
    std::unordered_set<const UObject*> weapons;
    for (std::int32_t i = 0; i < count; ++i) {
        const std::byte* entry = entries + static_cast<std::size_t>(i) * sdk::offsets::kLockerEntrySize;
        weapons.insert(sdk::ue::Read<const UObject*>(entry, sdk::offsets::kStorageItemObject));
    }
    return weapons;
}

bool Call(UObject* locker, std::string_view function, UObject* gun)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(locker), function));
    return params.SetUObject(names::kInventoryWeapon, gun) && sdk::call::Invoke(locker, params);
}

bool Held(UObject* inventory, UObject* weapon)
{
    return items_kit::ItemCount(inventory, weapon).value_or(0) > 0;
}

}

const char* MissingUnlock()
{
    const bool ok = items_kit::HasFunction(names::kInventoryGameplayStatics, names::kGetPlayerEquipmentStorage) &&
                    items_kit::HasFunction(names::kInventoryEquipmentStorage, names::kAddInventoryWeaponToLocker) &&
                    items_kit::HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) &&
                    items_kit::HasFunction(names::kInventoryEquipmentStorage,
                                           names::kRemoveInventoryWeaponFromLocker) &&
                    items_kit::HasFunction(names::kPlayerInventoryComponent, names::kGetItemCount);
    return ok ? nullptr : "The gun locker is not in this game version.";
}

progress::Change UnlockAll()
{
    const auto* guns = Guns();
    UObject* inventory = items_kit::Inventory();
    UObject* locker = guns && inventory ? Locker() : nullptr;
    if (!locker) {
        return {progress::Outcome::NotLoaded};
    }
    const auto has = InLocker(locker);
    if (!has) {
        return {progress::Outcome::Failed};
    }
    progress::Change change{progress::Outcome::Nothing};
    for (UObject* gun : *guns) {
        if (has->contains(gun) || Held(inventory, gun)) {
            continue;
        }
        if (!Call(locker, names::kAddInventoryWeaponToLocker, gun)) {
            return {progress::Outcome::Failed, change.count};
        }
        xt::log::Info("unlock locker: {}", items_kit::ItemName(gun));
        change.outcome = progress::Outcome::Done;
        ++change.count;
    }
    // Test guns and NPC guns an earlier build put in the locker come back out.
    for (const UObject* other : *has) {
        auto* gun = const_cast<UObject*>(other);
        if (gun && !items_kit::Named(gun, names::kPlayerGuns) &&
            Call(locker, names::kRemoveInventoryWeaponFromLocker, gun)) {
            xt::log::Info("unlock locker: took out {}", items_kit::ItemName(gun));
        }
    }
    return change;
}

std::optional<readout::Value> Owned()
{
    const auto* guns = Guns();
    UObject* inventory = items_kit::Inventory();
    UObject* locker = guns && inventory ? Locker() : nullptr;
    if (!locker) {
        return std::nullopt;
    }
    const auto has = InLocker(locker);
    if (!has) {
        return std::nullopt;
    }
    readout::Value value{0, static_cast<std::int64_t>(guns->size())};
    for (UObject* gun : *guns) {
        value.value += has->contains(gun) || Held(inventory, gun) ? 1 : 0;
    }
    return value;
}

std::optional<std::unordered_set<const UObject*>> Contents()
{
    const UObject* locker = Locker();
    return locker ? InLocker(locker) : std::nullopt;
}

bool Add(UObject* gun)
{
    UObject* locker = Locker();
    return locker && gun && Call(locker, names::kAddInventoryWeaponToLocker, gun);
}

bool Remove(UObject* gun)
{
    UObject* locker = Locker();
    return locker && gun && Call(locker, names::kRemoveInventoryWeaponFromLocker, gun);
}

}
