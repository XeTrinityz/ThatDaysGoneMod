#include "game/weapons.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace tdgm::game::weapons {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;
using weapons_kit::Ask;
using weapons_kit::Call;
using weapons_kit::GunInHand;
using weapons_kit::Has;
using weapons_kit::HasInHand;
using weapons_kit::WeaponClass;

// A full pass over the object table costs a few milliseconds, so it is spread over many frames.
constexpr std::int32_t kObjectsPerFrame = 500;
// Each weapon switched on costs a function call, so only a few are done in one frame.
constexpr std::int32_t kSwitchesPerFrame = 2;

// A gun, or a part on it, whose loudness to the AI was zeroed, and what it was.
struct Silenced {
    UObject* object;
    UObject* gun;
    std::span<const std::string_view> path;
    float volume;
};

// Game thread only.
std::int32_t cursor = 0;
std::vector<UObject*> changed;
std::vector<Silenced> silenced;

std::optional<std::uint8_t> SilencerSlot()
{
    const sdk::ue::UProperty* param = sdk::reflect::FindProperty(
        sdk::reflect::FindFunction(WeaponClass(), names::kFindWeaponPart), names::kHardPoint);
    return param ? sdk::reflect::EnumValue(sdk::ue::EnumOf(param), names::kHardPointSilencer) : std::nullopt;
}

// Null when the gun has no suppressor on, or the lookup failed.
UObject* SuppressorOf(UObject* gun)
{
    const auto slot = SilencerSlot();
    sdk::call::Params find(sdk::reflect::FindFunction(sdk::ue::ClassOf(gun), names::kFindWeaponPart));
    if (!slot || !find.SetByte(names::kHardPoint, *slot) || !sdk::call::Invoke(gun, find)) {
        return nullptr;
    }
    return find.GetUObject(names::kReturnValue);
}

bool IsSilenced(const UObject* object)
{
    return std::ranges::any_of(silenced, [object](const Silenced& entry) { return entry.object == object; });
}

// Zeroes the value and remembers it. The gun takes it up on its next config rebuild.
bool Silence(UObject* object, UObject* gun, std::span<const std::string_view> path)
{
    const auto volume = sdk::reflect::ReadFloat(object, path);
    if (!volume || !sdk::reflect::WriteFloat(object, path, 0.0f)) {
        return false;
    }
    silenced.push_back({object, gun, path, *volume});
    xt::log::Info("silent weapons on for {}, was {}", sdk::engine::ObjectName(object), *volume);
    return true;
}

bool OwnedByPlayer(const UObject* weapon)
{
    const UObject* owner = sdk::reflect::ReadObject(weapon, names::kOwner);
    return owner && (owner == session::Pawn() || owner == session::PlayerController());
}

bool SetOn(UObject* weapon, bool on)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(weapon), names::kSetWeaponInfiniteAmmo));
    return params.SetBool(names::kInfiniteAmmo, on) && sdk::call::Invoke(weapon, params);
}

// Reloads and the HUD use the player's own count for the gun's ammo type. The weapon's infinite ammo flag only stops
// a reload taking from that count, so the count is kept at its maximum too.
bool FillReserve(UObject* gun)
{
    const auto at = sdk::reflect::PathOffset(WeaponClass(), sdk::symbols::kWeaponAmmoType, names::kByteProperty);
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    if (!at || !inventory) {
        return false;
    }
    const std::uint8_t ammo = sdk::ue::Read<std::uint8_t>(gun, *at);
    sdk::ue::UClass* inventoryClass = sdk::ue::ClassOf(inventory);
    sdk::call::Params most(sdk::reflect::FindFunction(inventoryClass, names::kGetAmmoMaxCount));
    sdk::call::Params count(sdk::reflect::FindFunction(inventoryClass, names::kGetAmmoCount));
    if (!most.SetByte(names::kAmmoID, ammo) || !count.SetByte(names::kAmmoID, ammo) ||
        !sdk::call::Invoke(inventory, most) || !sdk::call::Invoke(inventory, count)) {
        return false;
    }
    const auto full = most.GetInt(names::kReturnValue);
    const auto held = count.GetInt(names::kReturnValue);
    if (!full || !held) {
        return false;
    }
    // Ammo types the player cannot carry have no maximum.
    if (*full <= 0 || *held >= *full) {
        return true;
    }
    sdk::call::Params set(sdk::reflect::FindFunction(inventoryClass, names::kSetAmmoCount));
    return set.SetByte(names::kAmmoID, ammo) && set.SetInt(names::kItemCount, *full) &&
           sdk::call::Invoke(inventory, set);
}

// Only guns and bows. Throwables, traps and melee weapons are BendWeapons too and are left alone.
bool Give(UObject* weapon)
{
    if (!Ask(weapon, names::kIsGun) || !SetOn(weapon, true)) {
        return false;
    }
    changed.push_back(weapon);
    xt::log::Info("infinite ammo on for {}", sdk::engine::ObjectName(weapon));
    return true;
}

void ScanSlice()
{
    const sdk::ue::UClass* weaponClass = sdk::reflect::FindClass(names::kBendWeapon);
    const std::int32_t count = sdk::engine::ObjectCount();
    if (!weaponClass || count == 0) {
        return;
    }
    const std::int32_t end = std::min(cursor + kObjectsPerFrame, count);
    std::int32_t switched = 0;
    for (std::int32_t i = cursor; i < end; ++i) {
        UObject* object = sdk::engine::ObjectAt(i);
        if (!object || !sdk::reflect::IsA(object, weaponClass) || !OwnedByPlayer(object) ||
            std::find(changed.begin(), changed.end(), object) != changed.end()) {
            continue;
        }
        if (Give(object)) {
            // After a load every weapon is new at once, so the work is spread over frames.
            if (++switched == kSwitchesPerFrame) {
                cursor = i + 1;
                return;
            }
        }
    }
    if (end < count) {
        cursor = end;
        return;
    }
    cursor = 0;
}

}

const char* MissingInfiniteAmmo()
{
    const bool found =
        HasInHand() && Has(names::kBendWeapon, names::kSetWeaponInfiniteAmmo) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kActor), names::kOwner) &&
        sdk::reflect::PathOffset(WeaponClass(), sdk::symbols::kWeaponAmmoType, names::kByteProperty).has_value() &&
        Has(names::kBendPlayerController, names::kGetInventoryComponent) &&
        Has(names::kPlayerInventoryComponent, names::kGetAmmoCount) &&
        Has(names::kPlayerInventoryComponent, names::kGetAmmoMaxCount) &&
        Has(names::kPlayerInventoryComponent, names::kSetAmmoCount);
    return found ? nullptr : "Needs BendWeapon.SetWeaponInfiniteAmmo. Not found in this game build.";
}

bool SetInfiniteAmmo(bool on)
{
    // Weapons that are gone, for example after a level change, are forgotten.
    std::erase_if(changed, [](const UObject* weapon) { return !sdk::engine::IsLive(weapon); });

    if (on) {
        if (!session::Pawn()) {
            return false;
        }
        // The scan takes a while to reach a gun picked up after it passed, so the one in hand is done at once.
        UObject* gun = GunInHand();
        if (gun && std::ranges::find(changed, gun) == changed.end()) {
            Give(gun);
        }
        ScanSlice();
        return !gun || FillReserve(gun);
    }

    for (UObject* weapon : changed) {
        SetOn(weapon, false);
    }
    if (!changed.empty()) {
        xt::log::Info("infinite ammo off for {} weapons", changed.size());
    }
    changed.clear();
    cursor = 0;
    return true;
}

const char* MissingSilentWeapons()
{
    const bool found =
        HasInHand() && SilencerSlot() && Has(names::kBendWeapon, names::kForceRebuildWeaponsConfig) &&
        sdk::reflect::PathOffset(WeaponClass(), sdk::symbols::kFireNoise, names::kFloatProperty).has_value() &&
        sdk::reflect::PathOffset(sdk::reflect::FindClass(names::kBendWeaponPart), sdk::symbols::kPartFireNoise,
                                 names::kFloatProperty)
            .has_value();
    return found ? nullptr : "Needs BendWeapon.WeaponConfig.SoundData.FireSoundAIVolume. Not found in this game build.";
}

const char* MissingInfiniteSuppressor()
{
    const bool found = HasInHand() && SilencerSlot() && Has(names::kBendWeaponPart, names::kGetMaxNumOfUses) &&
                       Has(names::kBendPlayerController, names::kIsAiming) &&
                       sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendWeaponPart), names::kNumberOfUses);
    return found ? nullptr : "Needs BendWeaponPart.NumberOfUses. Not found in this game build.";
}

bool SetSilentWeapons(bool on)
{
    std::erase_if(silenced, [](const Silenced& entry) {
        return !sdk::engine::IsLive(entry.object) || !sdk::engine::IsLive(entry.gun);
    });

    if (!on) {
        std::vector<UObject*> guns;
        for (const Silenced& entry : silenced) {
            sdk::reflect::WriteFloat(entry.object, entry.path, entry.volume);
            if (std::ranges::find(guns, entry.gun) == guns.end()) {
                guns.push_back(entry.gun);
            }
        }
        for (UObject* gun : guns) {
            Call(gun, names::kForceRebuildWeaponsConfig);
        }
        if (!guns.empty()) {
            xt::log::Info("silent weapons off for {} weapons", guns.size());
        }
        silenced.clear();
        return true;
    }

    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    if (!gun) {
        return true;
    }
    bool rebuild = false;
    if (!IsSilenced(gun)) {
        if (!Silence(gun, gun, sdk::symbols::kFireNoise)) {
            return false;
        }
        rebuild = true;
    }
    // A suppressor brings its own loudness, which replaces the gun's on a rebuild.
    UObject* suppressor = SuppressorOf(gun);
    if (suppressor && !IsSilenced(suppressor) && Silence(suppressor, gun, sdk::symbols::kPartFireNoise)) {
        rebuild = true;
    }
    return !rebuild || Call(gun, names::kForceRebuildWeaponsConfig);
}

bool SetInfiniteSuppressor(bool on)
{
    if (!on) {
        return true;
    }
    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    UObject* part = gun ? SuppressorOf(gun) : nullptr;
    if (!part) {
        return true;
    }
    sdk::call::Params most(sdk::reflect::FindFunction(sdk::ue::ClassOf(part), names::kGetMaxNumOfUses));
    if (!sdk::call::Invoke(part, most)) {
        return false;
    }
    const auto maxUses = most.GetInt(names::kReturnValue);
    const auto uses = sdk::reflect::ReadInt(part, names::kNumberOfUses);
    if (!maxUses || !uses) {
        return false;
    }
    // Each shot stores the count less one in the part and in the inventory, so one over the maximum makes a shot
    // land on full. Taking the suppressor off stores the count as it is, so it is only held over while aiming.
    // A suppressor at 0 uses has already broken, and writing the count back would not mend it.
    const std::int32_t target = Ask(session::PlayerController(), names::kIsAiming) ? *maxUses + 1 : *maxUses;
    if (*uses > 0 && *uses <= *maxUses + 1 && *uses != target) {
        sdk::reflect::WriteInt(part, names::kNumberOfUses, target);
    }
    return true;
}

}
