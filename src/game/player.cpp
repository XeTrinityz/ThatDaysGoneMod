#include "game/player.h"

#include "xt/core/log.h"
#include "game/player_grapple.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tdgm::game::player {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Game thread only.
UObject* halfDamageAppliedTo = nullptr;
bool halfDamageApplied = false;

// Actor.bCanBeDamaged gates the pawn's damage check and its force kill. Unlike m_bIgnoreDamage the AI never reads it,
// so enemies keep attacking.
UObject* godModePawn = nullptr;
// Set once health was filled for the current grab.
bool grabHealed = false;

// Loudness of each kind of movement. Blueprints read these when the player moves.
constexpr std::array kNoiseVolumes = {
    names::kNoiseVolumeCrouchRun, names::kNoiseVolumeFastWalk, names::kNoiseVolumeJog,  names::kNoiseVolumeRun,
    names::kNoiseVolumeSprint,    names::kNoiseVolumeRoll,     names::kNoiseVolumeLand, names::kNoiseVolumeLadder,
};
UObject* silentPawn = nullptr;
std::array<float, kNoiseVolumes.size()> savedNoiseVolumes{};

// The game reads one flag on landing and the other while still in the air.
constexpr std::array kFallFlags = {names::kCanTakeFallingDamage, names::kCanTakeFallingDamageBeforeLanding};
UObject* noFallPawn = nullptr;
std::array<bool, kFallFlags.size()> savedFallFlags{};

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasPawnLookup()
{
    return HasFunction(names::kBendPlayerController, names::kGetBendPlayerPawn);
}

bool HasPawnProperty(std::string_view property)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPawn), property) != nullptr;
}

// Stamina and focus are filled up only once they drop below this share. The HUD shows their bars whenever the value
// changes and hides them when full, so filling every frame made the bars flicker.
constexpr float kRefillBelow = 0.5f;

bool CallNoArgs(UObject* object, std::string_view function)
{
    if (!object) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params);
}

// Game thread. The share of the stat from 0 to 1, read through the attribute named like its BendAttributeSet property.
std::optional<float> AttributeShare(std::string_view attribute)
{
    const sdk::ue::UProperty* property =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendAttributeSet), attribute);
    UObject* manager = sdk::reflect::ReadObject(session::Pawn(), names::kAbilitySystemComponent);
    if (!property || !manager) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kGetAttributePercentage));
    if (!params.SetName(names::kName, sdk::ue::NameOf(property)) || !sdk::call::Invoke(manager, params)) {
        return std::nullopt;
    }
    return params.GetFloat(names::kReturnValue);
}

// Fills the stat when it runs low, or every time when its level cannot be read.
bool Refill(std::string_view attribute, std::string_view fill)
{
    const auto share = AttributeShare(attribute);
    return (share && *share >= kRefillBelow) || CallNoArgs(session::PlayerController(), fill);
}

bool HasAttribute(std::string_view attribute)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPlayerPawn), names::kAbilitySystemComponent) &&
           HasFunction(names::kBendAbilitySystemComponent, names::kGetAttributePercentage) &&
           sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendAttributeSet), attribute);
}

}

const char* MissingStamina()
{
    return HasFunction(names::kBendPlayerController, names::kSetStaminaToMax) && HasAttribute(names::kStamina)
               ? nullptr
               : "Needs BendPlayerController.SetStaminaToMax. Not found in this game build.";
}

const char* MissingFocus()
{
    return HasFunction(names::kBendPlayerController, names::kSetFocusToMax) && HasAttribute(names::kFocus)
               ? nullptr
               : "Needs BendPlayerController.SetFocusToMax. Not found in this game build.";
}

const char* MissingGodMode()
{
    return HasPawnLookup() && sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kActor), names::kCanBeDamaged)
               ? nullptr
               : "Needs Actor.bCanBeDamaged. Not found in this game build.";
}

const char* MissingHalfDamage()
{
    return HasPawnLookup() && HasFunction(names::kBendPawn, names::kSetTakeHalfDamage)
               ? nullptr
               : "Needs BendPawn.SetTakeHalfDamage. Not found in this game build.";
}

const char* MissingSilentFootsteps()
{
    sdk::ue::UClass* pawn = sdk::reflect::FindClass(names::kBendPawn);
    for (const std::string_view name : kNoiseVolumes) {
        if (!sdk::reflect::FindProperty(pawn, name)) {
            return "Needs BendPawn.NoiseVolumeRun and its siblings. Not found in this game build.";
        }
    }
    return HasPawnLookup() ? nullptr : "Needs BendPlayerController.GetBendPlayerPawn. Not found in this game build.";
}

const char* MissingHeal()
{
    return HasPawnLookup() && HasPawnProperty(names::kHealth) && HasPawnProperty(names::kMaxHealth)
               ? nullptr
               : "Needs BendPawn.Health and MaxHealth. Not found in this game build.";
}

const char* MissingNoFallDamage()
{
    for (const std::string_view name : kFallFlags) {
        if (!HasPawnProperty(name)) {
            return "Needs BendPawn.bCanTakeFallingDamage. Not found in this game build.";
        }
    }
    return HasPawnLookup() ? nullptr : "Needs BendPlayerController.GetBendPlayerPawn. Not found in this game build.";
}

bool FillStamina()
{
    return Refill(names::kStamina, names::kSetStaminaToMax);
}

bool FillFocus()
{
    return Refill(names::kFocus, names::kSetFocusToMax);
}

bool SetGodMode(bool on)
{
    UObject* pawn = session::Pawn();
    if (!on) {
        if (godModePawn && godModePawn == pawn) {
            // Always back on. A saved value can only carry over a pawn left stuck by an earlier run.
            sdk::reflect::WriteBool(pawn, names::kCanBeDamaged, true);
            xt::log::Info("invincibility off, can be damaged {}, ignore damage {}",
                            sdk::reflect::ReadBool(pawn, names::kCanBeDamaged).value_or(false),
                            sdk::reflect::ReadBool(pawn, names::kIgnoreDamage).value_or(false));
        }
        godModePawn = nullptr;
        grabHealed = false;
        return true;
    }
    if (!pawn) {
        return false;
    }
    const auto canBeDamaged = sdk::reflect::ReadBool(pawn, names::kCanBeDamaged);
    if (!canBeDamaged) {
        return false;
    }
    if (godModePawn != pawn) {
        godModePawn = pawn;
        xt::log::Info("invincibility on for {}", sdk::engine::ObjectName(pawn));
    }
    player_grapple::SetAutoEscape(true);
    // A grab kill that fires while the pawn cannot be damaged does nothing, and the game waits behind a black screen
    // for a death that never comes. So damage is back on for the whole grab, which the escape above wins. Health is
    // filled when the grab starts, in case a low bar makes the grab lethal.
    if (player_grapple::InGrab()) {
        if (!*canBeDamaged) {
            sdk::reflect::WriteBool(pawn, names::kCanBeDamaged, true);
        }
        if (!grabHealed) {
            grabHealed = true;
            xt::log::Info("invincibility: grabbed, damage back on until the grab ends");
            Heal();
        }
        return true;
    }
    grabHealed = false;
    // Checked every frame, because the pawn sets the flag again when it begins play.
    if (*canBeDamaged) {
        sdk::reflect::WriteBool(pawn, names::kCanBeDamaged, false);
    }
    return true;
}

bool SetHalfDamage(bool on)
{
    UObject* pawn = session::Pawn();
    if (!pawn) {
        return !on;
    }
    if (pawn == halfDamageAppliedTo && halfDamageApplied == on) {
        return true;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(pawn), names::kSetTakeHalfDamage));
    if (!params.SetBool(names::kHalfDamage, on) || !sdk::call::Invoke(pawn, params)) {
        return false;
    }
    halfDamageAppliedTo = pawn;
    halfDamageApplied = on;
    xt::log::Info("half damage {}", on ? "on" : "off");
    return true;
}

bool SetSilentFootsteps(bool on)
{
    UObject* pawn = session::Pawn();
    if (!on) {
        if (silentPawn && silentPawn == pawn) {
            for (std::size_t i = 0; i < kNoiseVolumes.size(); ++i) {
                sdk::reflect::WriteFloat(pawn, kNoiseVolumes[i], savedNoiseVolumes[i]);
            }
            xt::log::Info("silent footsteps off");
        }
        silentPawn = nullptr;
        return true;
    }
    if (!pawn) {
        return false;
    }
    // Checked every frame, so a new pawn or a value the game sets again is caught. Only a live value is saved.
    for (std::size_t i = 0; i < kNoiseVolumes.size(); ++i) {
        const auto volume = sdk::reflect::ReadFloat(pawn, kNoiseVolumes[i]);
        if (!volume) {
            return false;
        }
        if (*volume != 0.0f) {
            savedNoiseVolumes[i] = *volume;
            sdk::reflect::WriteFloat(pawn, kNoiseVolumes[i], 0.0f);
        }
    }
    if (silentPawn != pawn) {
        xt::log::Info("silent footsteps on for {}", sdk::engine::ObjectName(pawn));
    }
    silentPawn = pawn;
    return true;
}

bool Heal()
{
    UObject* pawn = session::Pawn();
    const auto health = sdk::reflect::ReadFloat(pawn, names::kHealth);
    const auto max = sdk::reflect::ReadFloat(pawn, names::kMaxHealth);
    if (!health || !max || !sdk::reflect::WriteFloat(pawn, names::kHealth, *max)) {
        return false;
    }
    // BendAttributeSet also has Health and MaxHealth, but they do not follow the pawn's. The game's own refill writes
    // only the pawn, so this does too.
    xt::log::Info("heal: health {:.1f} to {:.1f}", *health, *max);
    return true;
}

bool Hurt(float share)
{
    UObject* pawn = session::Pawn();
    const auto health = sdk::reflect::ReadFloat(pawn, names::kHealth);
    const auto max = sdk::reflect::ReadFloat(pawn, names::kMaxHealth);
    const auto armor = sdk::reflect::ReadFloat(pawn, names::kUnderArmorHealth);
    if (!health || !max || !armor) {
        return false;
    }
    // The HUD bar runs from UnderArmorHealth to MaxHealth, so the cut is a share of that and stops one point above it.
    const float floor = *armor + 1.0f;
    const float target = std::max(floor, *health - share * (*max - *armor));
    if (target >= *health || !sdk::reflect::WriteFloat(pawn, names::kHealth, target)) {
        return false;
    }
    xt::log::Info("hurt: health {:.1f} to {:.1f}", *health, target);
    return true;
}

std::optional<readout::Value> Health()
{
    UObject* pawn = session::Pawn();
    const auto health = pawn ? sdk::reflect::ReadFloat(pawn, names::kHealth) : std::nullopt;
    const auto max = pawn ? sdk::reflect::ReadFloat(pawn, names::kMaxHealth) : std::nullopt;
    const auto armor = pawn ? sdk::reflect::ReadFloat(pawn, names::kUnderArmorHealth) : std::nullopt;
    if (!health || !max || !armor) {
        return std::nullopt;
    }
    // The HUD (HudWeapon::CheckHealth) leaves out the under armor share and floors the rest into 0 to 999.
    const auto shown = [&](float value) {
        return std::clamp<std::int64_t>(static_cast<std::int64_t>(std::floor(value - *armor)), 0, 999);
    };
    return readout::Value{shown(*health), shown(*max)};
}

bool SetNoFallDamage(bool on)
{
    UObject* pawn = session::Pawn();
    if (!on) {
        if (noFallPawn && noFallPawn == pawn) {
            for (std::size_t i = 0; i < kFallFlags.size(); ++i) {
                sdk::reflect::WriteBool(pawn, kFallFlags[i], savedFallFlags[i]);
            }
            xt::log::Info("no fall damage off");
        }
        noFallPawn = nullptr;
        return true;
    }
    if (!pawn) {
        return false;
    }
    std::array<bool, kFallFlags.size()> current{};
    for (std::size_t i = 0; i < kFallFlags.size(); ++i) {
        const auto flag = sdk::reflect::ReadBool(pawn, kFallFlags[i]);
        if (!flag) {
            return false;
        }
        current[i] = *flag;
    }
    if (noFallPawn != pawn) {
        savedFallFlags = current;
        noFallPawn = pawn;
        xt::log::Info("no fall damage on for {}", sdk::engine::ObjectName(pawn));
    }
    // Checked every frame, because the game copies these flags onto the pawn again when it spawns.
    for (std::size_t i = 0; i < kFallFlags.size(); ++i) {
        if (current[i]) {
            savedFallFlags[i] = true;
            sdk::reflect::WriteBool(pawn, kFallFlags[i], false);
        }
    }
    return true;
}

}
