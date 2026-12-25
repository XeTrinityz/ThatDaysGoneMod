#include "game/bike_damage.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <optional>
#include <string_view>

namespace tdgm::game::bike_damage {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Game thread only.
UObject* heldPart = nullptr;
bool savedDamage = true;
float heldHealth = 0.0f;
bool flipLogged = false;
bool healthLogged = false;

sdk::call::Params ParamsFor(UObject* part, std::string_view function)
{
    return sdk::call::Params(sdk::reflect::FindFunction(sdk::ue::ClassOf(part), function));
}

std::optional<bool> IsDamageOn(UObject* part)
{
    auto params = ParamsFor(part, names::kIsDamageEnabled);
    return sdk::call::Invoke(part, params) ? params.GetBool(names::kReturnValue) : std::nullopt;
}

std::optional<float> HealthOf(UObject* part)
{
    auto params = ParamsFor(part, names::kGetHealth);
    return sdk::call::Invoke(part, params) ? params.GetFloat(names::kReturnValue) : std::nullopt;
}

bool SetDamageOn(UObject* part, bool on)
{
    auto params = ParamsFor(part, names::kSetDamageEnabled);
    return params.SetBool(names::kEnabled, on) && sdk::call::Invoke(part, params);
}

bool SetHealth(UObject* part, float health)
{
    auto params = ParamsFor(part, names::kSetHealth);
    return params.SetFloat(names::kHealth, health) && sdk::call::Invoke(part, params);
}

}

const char* Missing()
{
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendVehicleDamage);
    for (const std::string_view function :
         {names::kSetDamageEnabled, names::kIsDamageEnabled, names::kGetHealth, names::kSetHealth}) {
        if (!sdk::reflect::FindFunction(type, function)) {
            return "Needs BendVehicleDamage.SetDamageEnabled, IsDamageEnabled, GetHealth and SetHealth. Not found in "
                   "this game build.";
        }
    }
    return nullptr;
}

bool Hold(UObject* part)
{
    if (!part) {
        return false;
    }
    // The flag lives on the damage info asset, which a new bike can share. So the new part's value is only the
    // game's own when the old part was put back first.
    bool readSaved = !heldPart;
    if (part != heldPart) {
        if (sdk::engine::IsLive(heldPart)) {
            readSaved = SetDamageOn(heldPart, savedDamage);
        }
        heldPart = part;
        heldHealth = 0.0f;
        flipLogged = false;
        healthLogged = false;
        xt::log::Info("no bike damage holds {}", sdk::engine::ObjectName(part));
    }
    const auto damageOn = IsDamageOn(part);
    const auto health = HealthOf(part);
    if (!damageOn || !health) {
        return false;
    }
    if (readSaved || *damageOn) {
        savedDamage = *damageOn;
    }
    // Checked every frame, because a mission turns damage back on with StopDamageForMission.
    if (*damageOn) {
        if (!SetDamageOn(part, false)) {
            return false;
        }
        if (!readSaved && !flipLogged) {
            xt::log::Info("no bike damage turned damage off again after the game turned it on");
            flipLogged = true;
        }
    }
    // Health only drops past the flag through SetHealth, which blueprints can call.
    if (*health < heldHealth && SetHealth(part, heldHealth)) {
        if (!healthLogged) {
            xt::log::Info("no bike damage put health back from {:.0f} to {:.0f}", *health, heldHealth);
            healthLogged = true;
        }
        heldHealth = HealthOf(part).value_or(heldHealth);
    } else {
        heldHealth = *health;
    }
    return true;
}

bool Release(UObject* part)
{
    if (!heldPart) {
        return true;
    }
    UObject* target = sdk::engine::IsLive(heldPart) ? heldPart : part;
    if (!target || !SetDamageOn(target, savedDamage)) {
        return false;
    }
    xt::log::Info("no bike damage off, damage put back to {}", savedDamage ? "on" : "off");
    heldPart = nullptr;
    return true;
}

}
