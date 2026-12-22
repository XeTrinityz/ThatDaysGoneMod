#include "game/bike.h"

#include "xt/core/log.h"
#include "game/bike_damage.h"
#include "game/session.h"
#include "game/teleport.h"
#include "game/teleport_land.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace tdgm::game::bike {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// A search scans the whole object table, so a failed one is retried at most once a second.
constexpr auto kPartRetry = std::chrono::seconds(1);

// Game thread only.
std::chrono::steady_clock::time_point nextPartSearch;
UObject* partsOwner = nullptr;
UObject* fuelPart = nullptr;
UObject* damagePart = nullptr;
UObject* ridePawn = nullptr;
UObject* rideComponent = nullptr;
UObject* nitrousMovement = nullptr;
UObject* fallComponent = nullptr;
bool savedCanFall = true;

std::int32_t* FuelDebugVar()
{
    return reinterpret_cast<std::int32_t*>(sdk::engine::Resolve(sdk::offsets::kFuelDebugVar).address);
}

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasBikeLookup()
{
    return HasFunction(names::kBendPlayerController, names::kGetAssignedVehicle);
}

bool HasRideLookup()
{
    return HasFunction(names::kBendPlayerController, names::kGetBendPlayerPawn) &&
           HasFunction(names::kBendPawn, names::kGetRideVehicleComponent);
}

// The pawn keeps its ride component for life, so the getter only runs again for a new pawn.
UObject* RideComponent()
{
    UObject* pawn = session::Pawn();
    if (pawn != ridePawn || !sdk::engine::IsLive(rideComponent)) {
        ridePawn = pawn;
        rideComponent = sdk::call::CallGetter(pawn, names::kGetRideVehicleComponent);
    }
    return rideComponent;
}

std::optional<bool> CallBoolGetter(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetBool(names::kReturnValue) : std::nullopt;
}

bool SetCanFallOff(UObject* component, bool value)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(component), names::kSetCanFallOffVehicle));
    return params.SetBool(names::kEnable, value) && sdk::call::Invoke(component, params);
}

// The parts are components of the bike actor, so their Outer is the bike.
UObject* FindPart(std::string_view className, const UObject* owner)
{
    const UObject* type = sdk::reflect::FindClass(className);
    if (!type || !owner) {
        return nullptr;
    }
    const std::int32_t count = sdk::engine::ObjectCount();
    for (std::int32_t i = 0; i < count; ++i) {
        UObject* object = sdk::engine::ObjectAt(i);
        if (object && sdk::ue::OuterOf(object) == owner && sdk::reflect::IsA(object, type)) {
            return object;
        }
    }
    return nullptr;
}

void RefreshParts()
{
    UObject* bike = session::Bike();
    const bool partsLive = sdk::engine::IsLive(fuelPart) && sdk::engine::IsLive(damagePart);
    const auto now = std::chrono::steady_clock::now();
    if (bike == partsOwner && (partsLive || now < nextPartSearch)) {
        return;
    }
    nextPartSearch = now + kPartRetry;
    const bool sameBike = bike == partsOwner;
    partsOwner = bike;
    fuelPart = FindPart(names::kBendVehicleFuelComponent, bike);
    damagePart = FindPart(names::kBendVehicleDamage, bike);
    if (bike && !sameBike) {
        xt::log::Info("bike parts: fuel {}, damage {}", fuelPart ? sdk::engine::ObjectName(fuelPart) : "not found",
                        damagePart ? sdk::engine::ObjectName(damagePart) : "not found");
    }
}

std::optional<float> CallFloatGetter(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetFloat(names::kReturnValue) : std::nullopt;
}

bool CallOnPart(UObject* part, std::string_view function)
{
    if (!part) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(part), function));
    return sdk::call::Invoke(part, params);
}

}

const char* MissingInfiniteFuel()
{
    return FuelDebugVar() ? nullptr : "Needs the fuel debug variable. Not found in this game build.";
}

const char* MissingRefuel()
{
    return HasBikeLookup() && HasFunction(names::kBendVehicleFuelComponent, names::kFillUpFuel)
               ? nullptr
               : "Needs BendVehicleFuelComponent.FillUpFuel. Not found in this game build.";
}

const char* MissingRepair()
{
    return HasBikeLookup() && HasFunction(names::kBendVehicleDamage, names::kResetHealth)
               ? nullptr
               : "Needs BendVehicleDamage.ResetHealth. Not found in this game build.";
}

const char* MissingDamageToggle()
{
    return HasBikeLookup() ? bike_damage::Missing()
                           : "Needs BendPlayerController.GetAssignedVehicle. Not found in this game build.";
}

const char* MissingSummon()
{
    if (!HasBikeLookup() || !HasFunction(names::kBendPlayerController, names::kGetMountedVehicle)) {
        return "Needs BendPlayerController.GetAssignedVehicle. Not found in this game build.";
    }
    const char* reason = teleport::MissingTeleport();
    return reason ? reason : teleport::MissingLanding();
}

const char* MissingInfiniteNitrous()
{
    if (!HasRideLookup()) {
        return "Needs BendPawn.GetRideVehicleComponent. Not found in this game build.";
    }
    if (!HasFunction(names::kBendRideVehicleComponent, names::kGetVehicleMovementComponent)) {
        return "Needs BendRideVehicleComponent.GetVehicleMovementComponent. Not found in this game build.";
    }
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendMovementCompVehicleNoDrive),
                                      names::kBoostReserve0To1)
               ? nullptr
               : "Needs BendMovementComp_VehicleNoDrive.BoostReserve0To1. Not found in this game build.";
}

const char* MissingStayOnBike()
{
    if (!HasRideLookup()) {
        return "Needs BendPawn.GetRideVehicleComponent. Not found in this game build.";
    }
    for (const std::string_view function :
         {names::kSetCanFallOffVehicle, names::kGetCanFallOffVehicle, names::kIsDriver}) {
        if (!HasFunction(names::kBendRideVehicleComponent, function)) {
            return "Needs BendRideVehicleComponent.SetCanFallOffVehicle, GetCanFallOffVehicle and IsDriver. Not found "
                   "in this game build.";
        }
    }
    return nullptr;
}

bool SetInfiniteFuel(bool on)
{
    std::int32_t* variable = FuelDebugVar();
    if (!variable) {
        return false;
    }
    const std::int32_t value = on ? 1 : 0;
    if (*variable != value) {
        *variable = value;
        xt::log::Info("infinite fuel {}", on ? "on" : "off");
    }
    return true;
}

bool Refuel()
{
    RefreshParts();
    const bool ok = CallOnPart(fuelPart, names::kFillUpFuel);
    xt::log::Info("refuel {}", ok ? "done" : "failed, no bike fuel part");
    return ok;
}

bool Repair()
{
    RefreshParts();
    const bool ok = CallOnPart(damagePart, names::kResetHealth);
    xt::log::Info("repair {}", ok ? "done" : "failed, no bike damage part");
    return ok;
}

std::optional<readout::Value> Fuel()
{
    RefreshParts();
    const auto share = CallFloatGetter(fuelPart, names::kGetFuelRemaining0To1);
    if (!share) {
        return std::nullopt;
    }
    return readout::Value{std::llround(*share * 100.0f), std::nullopt, true};
}

std::optional<readout::Value> Health()
{
    RefreshParts();
    const auto health = CallFloatGetter(damagePart, names::kGetHealth);
    const auto max = CallFloatGetter(damagePart, names::kGetMaxHealth);
    if (!health || !max || *max <= 0.0f) {
        return std::nullopt;
    }
    // Rounded down, so a damaged bike never reads as 100%.
    return readout::Value{static_cast<std::int64_t>(std::floor(*health / *max * 100.0f)), std::nullopt, true};
}

bool SetDamageEnabled(bool enabled)
{
    RefreshParts();
    return enabled ? bike_damage::Release(damagePart) : bike_damage::Hold(damagePart);
}

UObject* RideMovement()
{
    return sdk::call::CallGetter(RideComponent(), names::kGetVehicleMovementComponent);
}

bool FillNitrous()
{
    UObject* movement = RideMovement();
    // The game clamps the reserve to 0 to 1, so 1 is a full tank.
    if (!movement || !sdk::reflect::WriteFloat(movement, names::kBoostReserve0To1, 1.0f)) {
        return false;
    }
    if (movement != nitrousMovement) {
        xt::log::Info("infinite nitrous on for {}", sdk::engine::ObjectName(movement));
        nitrousMovement = movement;
    }
    return true;
}

bool SetStayOnBike(bool on)
{
    if (!on) {
        if (sdk::engine::IsLive(fallComponent) && SetCanFallOff(fallComponent, savedCanFall)) {
            xt::log::Info("stay on the bike off, can fall off put back to {}", savedCanFall);
        }
        fallComponent = nullptr;
        return true;
    }
    UObject* component = RideComponent();
    const auto driving = CallBoolGetter(component, names::kIsDriver);
    if (!driving) {
        return false;
    }
    // GetCanFallOffVehicle reads the flag itself only for the driver, so nothing is read or changed until you ride.
    if (!*driving) {
        return true;
    }
    const auto canFall = CallBoolGetter(component, names::kGetCanFallOffVehicle);
    if (!canFall) {
        return false;
    }
    if (component != fallComponent) {
        if (sdk::engine::IsLive(fallComponent)) {
            SetCanFallOff(fallComponent, savedCanFall);
        }
        fallComponent = component;
        savedCanFall = *canFall;
        xt::log::Info("stay on the bike on for {}, could fall off {}", sdk::engine::ObjectName(component),
                        *canFall);
    }
    // Checked every frame, so a value the game sets again is caught and saved.
    if (*canFall) {
        savedCanFall = true;
        return SetCanFallOff(component, false);
    }
    return true;
}

bool Summon()
{
    UObject* controller = session::PlayerController();
    UObject* bike = sdk::call::CallGetter(controller, names::kGetAssignedVehicle);
    if (!bike) {
        xt::log::Info("summon bike: no bike assigned");
        return false;
    }
    if (sdk::call::CallGetter(controller, names::kGetMountedVehicle) == bike) {
        xt::log::Info("summon bike: already riding it");
        return false;
    }
    const auto here = teleport::Here();
    if (!here) {
        return false;
    }
    const bool moved = teleport_land::PlaceBike(bike, sdk::ue::FVector{here->x, here->y, here->z}, here->yaw);
    sdk::call::Params where(sdk::reflect::FindFunction(sdk::ue::ClassOf(bike), names::kGetActorLocation));
    const auto at = sdk::call::Invoke(bike, where) ? where.GetVector(names::kReturnValue) : std::nullopt;
    xt::log::Info("summon bike {}, you at {:.0f} {:.0f} {:.0f} facing {:.0f}, bike at {:.0f} {:.0f} {:.0f}",
                    moved ? "done" : "failed", here->x, here->y, here->z, here->yaw, at ? at->x : 0.0f,
                    at ? at->y : 0.0f, at ? at->z : 0.0f);
    return moved;
}

}
