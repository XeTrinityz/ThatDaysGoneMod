#include "game/weapons_clip.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::weapons_clip {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;
using weapons_kit::Call;
using weapons_kit::Has;
using weapons_kit::GunInHand;
using weapons_kit::WeaponClass;

// The looping fire sound keeps its rounds left in a byte.
constexpr std::int32_t kMostSoundRounds = 255;

// A gun that was given an endless clip. Unsynced is set when the sound's clip sync was on and got turned off here.
struct Clipped {
    UObject* gun;
    bool unsynced;
};

// Game thread only.
std::vector<Clipped> clipped;

std::optional<std::int32_t> AskInt(UObject* object, std::string_view function)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    if (!sdk::call::Invoke(object, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

std::optional<std::size_t> ReloadStateOffset()
{
    return sdk::reflect::PathOffset(WeaponClass(), symbols::kReloadState, names::kByteProperty);
}

// States 1 to 3 run from the start of a reload until the new rounds go in. Later states leave the clip as it ends up.
bool Reloading(const UObject* gun)
{
    const auto at = ReloadStateOffset();
    if (!at) {
        return true;
    }
    const std::uint8_t state = sdk::ue::Read<std::uint8_t>(gun, *at);
    return state >= 1 && state <= 3;
}

// The gun's looping fire sound while one plays, else null. The gun holds a handle whose first field points into the
// sound object.
UObject* FireLoop(const UObject* gun)
{
    const auto* handle = sdk::ue::Read<const std::byte*>(gun, offsets::kWeaponFireLoopHandle);
    const std::uintptr_t at = handle ? sdk::ue::Read<std::uintptr_t>(handle, 0) : std::uintptr_t{0};
    if (at <= offsets::kFireLoopHandleField) {
        return nullptr;
    }
    auto* sound = reinterpret_cast<UObject*>(at - offsets::kFireLoopHandleField);
    return sdk::engine::IsLive(sound) ? sound : nullptr;
}

// Full auto and burst guns play one looping sound per trigger pull. It plays as many rounds as the clip held when it
// started and counts them down, so a long burst would run it dry. Its count is held at the clip size instead.
void KeepFireLoopGoing(UObject* gun, std::int32_t rounds)
{
    if (sdk::reflect::ReadBool(gun, names::kUseLoopingFireSound) != true) {
        return;
    }
    UObject* sound = FireLoop(gun);
    UObject* audio = sound ? sdk::call::CallGetter(sdk::reflect::DefaultObject(sdk::reflect::FindClass(
                                                       names::kBendAudioManager)),
                                                   names::kGetBendAudioManager)
                           : nullptr;
    if (!audio) {
        return;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(audio), names::kSetSoundsLocalRegisterValue));
    if (params.SetUObject(names::kAudioComponent, sound) &&
        params.SetInt(names::kRegisterIndex, offsets::kFireLoopRoundsRegister) &&
        params.SetByte(names::kRegisterValue, static_cast<std::uint8_t>(std::min(rounds, kMostSoundRounds)))) {
        sdk::call::Invoke(audio, params);
    }
}

// Writes the clip count the HUD and the fire path read. Left alone during a reload, which sets the count itself.
bool FillClip(UObject* gun)
{
    if (Reloading(gun)) {
        return true;
    }
    const auto size = AskInt(gun, names::kGetAmmoPerClip);
    const auto count = AskInt(gun, names::kGetCurrentAmmoInClip);
    if (!size || !count) {
        return false;
    }
    if (*size <= 0) {
        return true;
    }
    if (*count < *size) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(gun), names::kSetCurrentAmmoInClip));
        if (!params.SetInt(names::kNewClipAmmo, *size) || !sdk::call::Invoke(gun, params)) {
            return false;
        }
    }
    KeepFireLoopGoing(gun, *size);
    return true;
}

Clipped* Find(const UObject* gun)
{
    const auto it = std::ranges::find(clipped, gun, &Clipped::gun);
    return it == clipped.end() ? nullptr : &*it;
}

void PutBack()
{
    for (const Clipped& entry : clipped) {
        if (entry.unsynced) {
            sdk::reflect::WriteBool(entry.gun, names::kDisableSoundAmmoSync, false);
        }
        // A rebuild copies the base config over the live one, which clears the endless clip flag.
        Call(entry.gun, names::kForceRebuildWeaponsConfig);
    }
    if (!clipped.empty()) {
        xt::log::Info("infinite clip off for {} weapons", clipped.size());
    }
    clipped.clear();
}

}

const char* MissingInfiniteClip()
{
    sdk::ue::UClass* gunClass = WeaponClass();
    const bool found = weapons_kit::HasInHand() &&
                       Has(names::kBendWeapon, names::kForceRebuildWeaponsConfig) &&
                       Has(names::kBendWeapon, names::kGetAmmoPerClip) &&
                       Has(names::kBendWeapon, names::kGetCurrentAmmoInClip) &&
                       Has(names::kBendWeapon, names::kSetCurrentAmmoInClip) &&
                       sdk::reflect::FindBoolPath(gunClass, symbols::kEndlessClip).has_value() &&
                       sdk::reflect::FindProperty(gunClass, names::kDisableSoundAmmoSync) &&
                       ReloadStateOffset().has_value();
    return found ? nullptr : "Needs BendWeapon.SetCurrentAmmoInClip. Not found in this game build.";
}

bool SetInfiniteClip(bool on)
{
    std::erase_if(clipped, [](const Clipped& entry) { return !sdk::engine::IsLive(entry.gun); });

    if (!on) {
        PutBack();
        return true;
    }
    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    if (!gun) {
        return true;
    }

    // The flag stops the fire path taking a round and blocks reloads. A rebuild clears it, so it is set again here.
    const auto endless = sdk::reflect::ReadBool(gun, symbols::kEndlessClip);
    const auto unsynced = sdk::reflect::ReadBool(gun, names::kDisableSoundAmmoSync);
    if (!endless || !unsynced) {
        return false;
    }
    if (!*endless && !sdk::reflect::WriteBool(gun, symbols::kEndlessClip, true)) {
        return false;
    }
    // Without this the looping fire sound copies its own falling round count into the clip every tick.
    const bool sync = !*unsynced;
    if (sync && !sdk::reflect::WriteBool(gun, names::kDisableSoundAmmoSync, true)) {
        return false;
    }
    if (Clipped* entry = Find(gun)) {
        entry->unsynced = entry->unsynced || sync;
    } else {
        clipped.push_back({gun, sync});
        xt::log::Info("infinite clip on for {}", sdk::engine::ObjectName(gun));
    }
    return FillClip(gun);
}

}
