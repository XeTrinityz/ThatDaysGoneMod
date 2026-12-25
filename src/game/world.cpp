#include "game/world.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <chrono>
#include <cmath>
#include <string_view>

namespace tdgm::game::world {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// The game counts from day 1.
constexpr int kMinDaysGone = 1;

// A miss scans the whole object table, so the manager lookup runs at most once a second.
constexpr auto kRetry = std::chrono::seconds(1);

// Game thread only.
UObject* manager = nullptr;
std::chrono::steady_clock::time_point nextManagerSearch;
UObject* timeSpeedAppliedTo = nullptr;
float timeSpeedApplied = 1.0f;
// Time speed and the clock freeze both set the multiplier, so each keeps the other's last request.
float timeSpeedWanted = 1.0f;
bool clockFrozen = false;
// The game's own multiplier, read from each manager before the first change. It starts at 24.
UObject* baseSpeedOf = nullptr;
float baseSpeed = 0.0f;
UObject* gameSpeedAppliedTo = nullptr;
float gameSpeedApplied = 1.0f;

sdk::ue::UClass* ManagerClass()
{
    return sdk::reflect::FindClass(names::kBendWorldManager);
}

sdk::ue::UFunction* ManagerFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(ManagerClass(), function);
}

UObject* Manager()
{
    if (sdk::engine::IsLive(manager)) {
        return manager;
    }
    manager = nullptr;
    const auto now = std::chrono::steady_clock::now();
    UObject* controller = session::PlayerController();
    if (!controller || now < nextManagerSearch) {
        return nullptr;
    }
    nextManagerSearch = now + kRetry;

    // GetWorldManager is static, so it is called on the class default object.
    sdk::call::Params params(ManagerFunction(names::kGetWorldManager));
    if (!params.SetUObject(names::kWorldContext, controller) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(ManagerClass()), params)) {
        return nullptr;
    }
    manager = params.GetUObject(names::kReturnValue);
    if (manager) {
        xt::log::Info("world manager {}", sdk::engine::ObjectName(manager));
    }
    return manager;
}

std::optional<float> ReadMultiplier(UObject* world)
{
    sdk::call::Params params(ManagerFunction(names::kGetWorldTimeMultiplier));
    if (!sdk::call::Invoke(world, params)) {
        return std::nullopt;
    }
    return params.GetFloat(names::kReturnValue);
}

sdk::ue::UFunction* StaticsFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kGameplayStatics), function);
}

std::optional<float> ReadGameSpeed(UObject* controller)
{
    sdk::call::Params params(StaticsFunction(names::kGetGlobalTimeDilation));
    if (!params.SetUObject(names::kWorldContextObject, controller) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kGameplayStatics)), params)) {
        return std::nullopt;
    }
    return params.GetFloat(names::kReturnValue);
}

bool Has(std::string_view function)
{
    return ManagerFunction(function) && ManagerFunction(names::kGetWorldManager);
}

bool ApplyClock(float scale, bool frozen)
{
    UObject* world = Manager();
    if (!world) {
        return false;
    }
    const float effective = frozen ? 0.0f : scale;
    if (world != timeSpeedAppliedTo || timeSpeedApplied != effective) {
        if (world != baseSpeedOf) {
            const auto base = ReadMultiplier(world);
            if (!base || *base <= 0.0f) {
                return false;
            }
            baseSpeedOf = world;
            baseSpeed = *base;
            xt::log::Info("game time multiplier is {}", baseSpeed);
        }
        const float multiplier = baseSpeed * effective;
        sdk::call::Params params(ManagerFunction(names::kSetWorldTimeMultiplier));
        if (!params.SetFloat(names::kMultiplier, multiplier) || !sdk::call::Invoke(world, params)) {
            return false;
        }
        timeSpeedAppliedTo = world;
        timeSpeedApplied = effective;
        xt::log::Info("time speed {}x{}, multiplier {}", scale, frozen ? ", frozen" : "", multiplier);
    }
    timeSpeedWanted = scale;
    clockFrozen = frozen;
    return true;
}

}

const char* MissingTime()
{
    return Has(names::kSetWorldTimeHour) && Has(names::kGetWorldTimeHour)
               ? nullptr
               : "Needs BendWorldManager.SetWorldTimeHour. Not found in this game build.";
}

const char* MissingTimeSpeed()
{
    return Has(names::kSetWorldTimeMultiplier) && Has(names::kGetWorldTimeMultiplier) ? nullptr
                                               : "Needs BendWorldManager.SetWorldTimeMultiplier. Not found in this game build.";
}

const char* MissingSyncClock()
{
    return Has(names::kSetWorldTimeOfDay) && !MissingTimeSpeed()
               ? nullptr
               : "Needs BendWorldManager.SetWorldTimeOfDay. Not found in this game build.";
}

const char* MissingGameSpeed()
{
    return StaticsFunction(names::kSetGlobalTimeDilation) && StaticsFunction(names::kGetGlobalTimeDilation)
               ? nullptr
               : "Needs GameplayStatics.SetGlobalTimeDilation. Not found in this game build.";
}

const char* MissingDaysGone()
{
    return Has(names::kSetWorldDaysGone) && Has(names::kGetWorldDaysGone)
               ? nullptr
               : "Needs BendWorldManager.SetWorldDaysGone. Not found in this game build.";
}

std::optional<int> Hour()
{
    UObject* world = Manager();
    if (!world) {
        return std::nullopt;
    }
    sdk::call::Params params(ManagerFunction(names::kGetWorldTimeHour));
    if (!sdk::call::Invoke(world, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

bool SetHour(int hour)
{
    UObject* world = Manager();
    sdk::call::Params params(ManagerFunction(names::kSetWorldTimeHour));
    if (!world || !params.SetInt(names::kHour, hour) || !sdk::call::Invoke(world, params)) {
        return false;
    }
    xt::log::Info("time set to {:02}:00", hour);
    return true;
}

bool SetTimeOfDay(float hours, bool canAdvanceDay)
{
    UObject* world = Manager();
    sdk::call::Params params(ManagerFunction(names::kSetWorldTimeOfDay));
    return world && params.SetFloat(names::kTimeOfDay, hours) &&
           params.SetBool(names::kCanAdvanceDay, canAdvanceDay) && sdk::call::Invoke(world, params);
}

bool SetTimeSpeed(float scale)
{
    return ApplyClock(scale, clockFrozen);
}

bool SetClockFrozen(bool frozen)
{
    return ApplyClock(timeSpeedWanted, frozen);
}

bool SetGameSpeed(float dilation)
{
    UObject* controller = session::PlayerController();
    if (!controller) {
        return false;
    }
    const bool unchanged = controller == gameSpeedAppliedTo && gameSpeedApplied == dilation;
    bool reapply = false;
    if (unchanged) {
        if (dilation == 1.0f) {
            return true;
        }
        // The game sets the speed back to 1 after its own slow motion, such as the weapon wheel. Apply ours again
        // then, but leave any other value it holds alone.
        const auto current = ReadGameSpeed(controller);
        if (!current || std::fabs(*current - 1.0f) > 0.001f) {
            return true;
        }
        reapply = true;
    }
    const sdk::ue::UClass* statics = sdk::reflect::FindClass(names::kGameplayStatics);
    sdk::call::Params params(StaticsFunction(names::kSetGlobalTimeDilation));
    if (!params.SetUObject(names::kWorldContextObject, controller) || !params.SetFloat(names::kTimeDilation, dilation) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(statics), params)) {
        return false;
    }
    gameSpeedAppliedTo = controller;
    gameSpeedApplied = dilation;
    if (reapply) {
        xt::log::Info("game speed {}x again, after the game reset it", dilation);
    } else {
        xt::log::Info("game speed {}x", dilation);
    }
    return true;
}

std::optional<int> DaysGone()
{
    UObject* world = Manager();
    if (!world) {
        return std::nullopt;
    }
    sdk::call::Params params(ManagerFunction(names::kGetWorldDaysGone));
    if (!sdk::call::Invoke(world, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

bool SetDaysGone(int days)
{
    if (days < kMinDaysGone) {
        return false;
    }
    UObject* world = Manager();
    const auto before = DaysGone();
    sdk::call::Params params(ManagerFunction(names::kSetWorldDaysGone));
    if (!world || !params.SetInt(names::kDays, days) || !sdk::call::Invoke(world, params)) {
        return false;
    }
    xt::log::Info("days gone {} to {}", before.value_or(-1), days);
    return true;
}

}
