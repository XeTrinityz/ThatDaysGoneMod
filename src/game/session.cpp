#include "game/session.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <atomic>
#include <chrono>
#include <string_view>

namespace tdgm::game::session {
namespace {

using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

std::atomic<bool> engineFailed = false;

// A miss scans the whole object table, so searches and bike lookups run at most once a second.
constexpr auto kRefresh = std::chrono::seconds(1);

// Game thread only.
UObject* controller = nullptr;
UObject* gameMode = nullptr;
UObject* bike = nullptr;
UObject* pawn = nullptr;
Clock::time_point nextSearch;
Clock::time_point nextBikeRefresh;
bool hordeKnown = false;
bool horde = false;

std::atomic<bool> ready = false;

UObject* Live(UObject* object)
{
    return sdk::engine::IsLive(object) ? object : nullptr;
}

UObject* Search(std::string_view className)
{
    return sdk::reflect::FindInstance(sdk::reflect::FindClass(className));
}

void RefreshObjects(Clock::time_point now)
{
    controller = Live(controller);
    gameMode = Live(gameMode);
    if ((controller && gameMode) || now < nextSearch) {
        return;
    }
    nextSearch = now + kRefresh;

    if (!controller && (controller = Search(sdk::names::kBendPlayerController))) {
        xt::log::Info("player controller {}", sdk::engine::ObjectName(controller));
    }
    if (!gameMode && (gameMode = Search(sdk::names::kBendGameMode))) {
        xt::log::Info("game mode {}", sdk::engine::ObjectName(gameMode));
    }
    ready = controller != nullptr;
}

void RefreshBike(Clock::time_point now)
{
    if (now < nextBikeRefresh) {
        bike = Live(bike);
        pawn = Live(pawn);
        return;
    }
    nextBikeRefresh = now + kRefresh;

    // The title screen has a live Deacon and bike behind it, so they only count once the main menu is gone.
    const UObject* mode = Live(gameMode);
    const bool mainMenu = mode && sdk::reflect::ReadBool(mode, sdk::names::kIsMainMenuActive).value_or(false);
    UObject* foundPawn = mainMenu ? nullptr : sdk::call::CallGetter(controller, sdk::names::kGetBendPlayerPawn);
    if (foundPawn != pawn) {
        xt::log::Info("pawn {}", foundPawn ? sdk::engine::ObjectName(foundPawn) : std::string("none"));
    }
    pawn = foundPawn;

    UObject* found = mainMenu ? nullptr : sdk::call::CallGetter(controller, sdk::names::kGetAssignedVehicle);
    if (!found && !mainMenu) {
        found = sdk::call::CallGetter(controller, sdk::names::kGetMountedVehicle);
    }
    if (found != bike) {
        xt::log::Info("bike {}", found ? sdk::engine::ObjectName(found) : std::string("none"));
    }
    bike = found;
}

void RefreshHorde()
{
    UObject* director = sdk::call::CallGetter(gameMode, sdk::names::kGetArcadeDirector);
    const bool active = director != nullptr;
    if (!hordeKnown || active != horde) {
        xt::log::Info("Horde Assault {}, director 0x{:X}, game mode {}", active ? "active" : "not active",
                        reinterpret_cast<std::uintptr_t>(director),
                        gameMode ? sdk::engine::ObjectName(gameMode) : std::string("none"));
    }
    hordeKnown = true;
    horde = active;
}

}

void Tick()
{
    const auto now = Clock::now();
    RefreshObjects(now);
    RefreshBike(now);
    RefreshHorde();
}

UObject* PlayerController()
{
    return controller;
}

UObject* Pawn()
{
    return pawn;
}

UObject* Bike()
{
    return bike;
}

bool InHordeAssault()
{
    return horde;
}

bool Ready()
{
    return ready;
}

void SetEngineFailed(bool failed)
{
    engineFailed = failed;
}

bool EngineFailed()
{
    return engineFailed;
}


}
