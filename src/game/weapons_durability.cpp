#include "game/weapons_durability.h"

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
#include <vector>

namespace tdgm::game::weapons_durability {
namespace {

namespace names = sdk::names;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;
using weapons_kit::Ask;
using weapons_kit::Call;
using weapons_kit::Has;
using weapons_kit::WeaponInHand;

// SetCurrentDurability clamps to the weapon's own maximum, so this fills any gun.
constexpr float kFullDurability = 1.0e9f;

// A melee weapon whose loss per hit was zeroed, and the game's value.
struct Unworn {
    UObject* weapon;
    std::int32_t perHit;
};

// Game thread only.
std::vector<Unworn> unworn;

// A hit tells the HUD the lowered health before a refill can land, so the bar dropped and came back. With no loss
// per hit it never drops.
bool KeepMeleeFull(UObject* weapon)
{
    const auto perHit = sdk::reflect::ReadInt(weapon, symbols::kMeleeWearPerHit);
    if (!perHit) {
        return false;
    }
    if (*perHit != 0) {
        if (!sdk::reflect::WriteInt(weapon, symbols::kMeleeWearPerHit, 0)) {
            return false;
        }
        // A rebuild brings the game's value back, so the newest one is kept for off.
        auto entry = std::ranges::find(unworn, weapon, &Unworn::weapon);
        if (entry == unworn.end()) {
            unworn.push_back({weapon, *perHit});
            xt::log::Info("infinite durability on for {}, was {} per hit", sdk::engine::ObjectName(weapon), *perHit);
        } else {
            entry->perHit = *perHit;
        }
    }
    // Fills a weapon that was already worn when picked up.
    return Call(weapon, names::kSetWeaponHealthToMax);
}

}

const char* MissingInfiniteDurability()
{
    const bool found =
        weapons_kit::HasInHand() && Has(names::kBendWeapon, names::kIsMelee) &&
        Has(names::kBendWeapon, names::kSetWeaponHealthToMax) && Has(names::kBendWeapon, names::kSetCurrentDurability) &&
        sdk::reflect::PathOffset(weapons_kit::WeaponClass(), symbols::kMeleeWearPerHit, names::kIntProperty)
            .has_value();
    return found ? nullptr
                 : "Needs BendWeapon.CurWeaponConfig.MeleeData.AmtOfHealthToTakeOffOfWpnPerHit. Not found in this "
                   "game build.";
}

bool SetInfiniteDurability(bool on)
{
    std::erase_if(unworn, [](const Unworn& entry) { return !sdk::engine::IsLive(entry.weapon); });

    if (!on) {
        for (const Unworn& entry : unworn) {
            // A value that is not 0 any more was already put back by a rebuild.
            if (sdk::reflect::ReadInt(entry.weapon, symbols::kMeleeWearPerHit) == 0) {
                sdk::reflect::WriteInt(entry.weapon, symbols::kMeleeWearPerHit, entry.perHit);
            }
        }
        if (!unworn.empty()) {
            xt::log::Info("infinite durability off for {} weapons", unworn.size());
        }
        unworn.clear();
        return true;
    }

    if (!session::Pawn()) {
        return false;
    }
    UObject* weapon = WeaponInHand();
    if (!weapon) {
        return true;
    }
    if (Ask(weapon, names::kIsMelee)) {
        return KeepMeleeFull(weapon);
    }
    if (!Ask(weapon, names::kIsGun)) {
        return true;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(weapon), names::kSetCurrentDurability));
    return params.SetFloat(names::kDurability, kFullDurability) && sdk::call::Invoke(weapon, params);
}

}
