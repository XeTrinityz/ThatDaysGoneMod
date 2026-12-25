#include "game/weapons_aim.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <cstring>
#include <optional>

namespace tdgm::game::weapons_aim {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using sdk::ue::UObject;

// The weapon caps its lock-on hit chance at the curve value for the target's distance times this modifier, and at 1.
// Any modifier this large makes the cap 1 wherever the curve is above zero.
constexpr float kModifier = 1000.0f;
constexpr float kSureHit = 1.0f;

// The pawn whose modifier was changed and the game's own value.
struct Lock {
    UObject* pawn = nullptr;
    float game = 1.0f;
};

// Game thread only.
Lock lock;

std::optional<float> ReadModifier(UObject* pawn)
{
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(pawn), names::kGetBlindFireAccuracySkillModifier));
    if (!sdk::call::Invoke(pawn, params)) {
        return std::nullopt;
    }
    return params.GetFloat(names::kReturnValue);
}

bool WriteModifier(UObject* pawn, float value)
{
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(pawn), names::kSetBlindFireAccuracySkillModifier));
    return params.SetFloat(names::kBlindFireAccuracyModifier, value) && sdk::call::Invoke(pawn, params);
}

// A shot at a locked target hits when this beats a random roll, and each shot lowers it. The weapon tick raises it
// again toward the cap, so with the cap at 1 this stays at 1.
void FillHitChance(UObject* gun)
{
    auto* field = reinterpret_cast<std::byte*>(gun) + offsets::kWeaponLockOnHitChance;
    if (sdk::ue::Read<float>(gun, offsets::kWeaponLockOnHitChance) < kSureHit) {
        std::memcpy(field, &kSureHit, sizeof(kSureHit));
    }
}

}

const char* MissingPerfectLockOn()
{
    const bool found = weapons_kit::HasInHand() &&
                       weapons_kit::Has(names::kBendPlayerPawn, names::kGetBlindFireAccuracySkillModifier) &&
                       weapons_kit::Has(names::kBendPlayerPawn, names::kSetBlindFireAccuracySkillModifier);
    return found ? nullptr
                 : "Needs BendPlayerPawn.SetBlindFireAccuracySkillModifier. Not found in this game build.";
}

bool SetPerfectLockOn(bool on)
{
    UObject* pawn = session::Pawn();
    if (!on) {
        // Only a modifier still as it was left is put back. One the game set since, from a skill, is its own.
        if (lock.pawn && pawn == lock.pawn && ReadModifier(pawn) == kModifier) {
            WriteModifier(pawn, lock.game);
            xt::log::Info("perfect lock-on off, modifier {}", lock.game);
        }
        lock = {};
        return true;
    }
    if (!pawn) {
        return false;
    }
    const auto now = ReadModifier(pawn);
    if (!now) {
        return false;
    }
    if (pawn != lock.pawn || *now != kModifier) {
        lock = {pawn, *now};
        if (!WriteModifier(pawn, kModifier)) {
            return false;
        }
        xt::log::Info("perfect lock-on on, game modifier {}", *now);
    }
    if (UObject* gun = weapons_kit::GunInHand()) {
        FillHitChance(gun);
    }
    return true;
}

}
