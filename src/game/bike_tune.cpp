#include "game/bike_tune.h"

#include "xt/core/log.h"
#include "game/bike.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cmath>
#include <string_view>

namespace tdgm::game::bike_tune {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

constexpr float kBoostSeconds = 5.0f;

// Game thread only.
UObject* speedMovement = nullptr;
float speedScale = 1.0f;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasRideMovement()
{
    return HasFunction(names::kBendPawn, names::kGetRideVehicleComponent) &&
           HasFunction(names::kBendRideVehicleComponent, names::kGetVehicleMovementComponent);
}

bool CallNoArgs(UObject* object, std::string_view function)
{
    if (!object) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params);
}

void PutBackTopSpeed()
{
    if (sdk::engine::IsLive(speedMovement) && CallNoArgs(speedMovement, names::kRemoveMaxSpeedOverride)) {
        xt::log::Info("top speed put back on {}", sdk::engine::ObjectName(speedMovement));
    }
    speedMovement = nullptr;
}

}

const char* MissingTopSpeed()
{
    if (!HasRideMovement()) {
        return "Needs BendRideVehicleComponent.GetVehicleMovementComponent. Not found in this game build.";
    }
    const bool found =
        HasFunction(names::kBendMovementCompVehicleNoDrive, names::kSetMaxSpeedOverride) &&
        HasFunction(names::kBendMovementCompVehicleNoDrive, names::kRemoveMaxSpeedOverride) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendMovementCompVehicleNoDrive), names::kMaxSpeed);
    return found ? nullptr
                 : "Needs BendMovementComp_VehicleNoDrive.SetMaxSpeedOverride and MaxSpeed. Not found in this game "
                   "build.";
}

const char* MissingBoost()
{
    return HasFunction(names::kBendPlayerController, names::kGetMountedVehicle) &&
                   HasFunction(names::kVehiclePawn, names::kActivateBoostForTime)
               ? nullptr
               : "Needs VehiclePawn.ActivateBoostForTime. Not found in this game build.";
}

const char* MissingFillSaddlebags()
{
    return HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                   HasFunction(names::kPlayerInventoryComponent, names::kBikeStorage) &&
                   HasFunction(names::kInventoryBikeStorage, names::kFillBikeAmmo)
               ? nullptr
               : "Needs InventoryBikeStorage.FillBikeAmmo. Not found in this game build.";
}

bool SetTopSpeedScale(float scale)
{
    if (std::fabs(scale - 1.0f) < 0.01f) {
        PutBackTopSpeed();
        return true;
    }
    UObject* movement = bike::RideMovement();
    if (!movement) {
        return true;
    }
    const auto maxSpeed = sdk::reflect::ReadFloat(movement, names::kMaxSpeed);
    if (!maxSpeed || *maxSpeed <= 0.0f) {
        return false;
    }
    if (movement != speedMovement) {
        PutBackTopSpeed();
        speedMovement = movement;
        speedScale = 0.0f;
    }
    // Set every frame, because the game sets its own override when the bike is badly damaged.
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(movement), names::kSetMaxSpeedOverride));
    if (!params.SetFloat(names::kOverrideSpeed, *maxSpeed * scale) || !sdk::call::Invoke(movement, params)) {
        return false;
    }
    if (scale != speedScale) {
        speedScale = scale;
        xt::log::Info("top speed {:.2f}x on {}, its max speed {:.0f}", scale, sdk::engine::ObjectName(movement),
                        *maxSpeed);
    }
    return true;
}

bool Boost()
{
    UObject* vehicle = sdk::call::CallGetter(session::PlayerController(), names::kGetMountedVehicle);
    if (!vehicle) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(vehicle), names::kActivateBoostForTime));
    const bool ok = params.SetFloat(names::kHowLong, kBoostSeconds) &&
                    params.SetBool(names::kIgnoreBoostDrain, true) &&
                    params.SetBool(names::kNeedsBoostUnlocked, false) && sdk::call::Invoke(vehicle, params);
    xt::log::Info("bike boost {}", ok ? "on" : "failed");
    return ok;
}

bool FillSaddlebags()
{
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    const bool ok = CallNoArgs(sdk::call::CallGetter(inventory, names::kBikeStorage), names::kFillBikeAmmo);
    xt::log::Info("fill saddlebags {}", ok ? "done" : "failed, no bike storage");
    return ok;
}

}
