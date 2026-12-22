#include "game/camera_free.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::camera_free {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using sdk::ue::FName;
using sdk::ue::UObject;

// From flying, the switch goes to a frozen camera, then an angle camera, then back to normal.
constexpr int kSwitchStepsToOff = 3;

// The move and look actions the player pawn binds. The camera flies on these, so the blocker lets them through.
constexpr std::array kFlyActions{
    names::kMoveForwardAction, names::kMoveRightAction, names::kMoveForwardKeyAction, names::kMoveBackwardKeyAction,
    names::kMoveLeftKeyAction, names::kMoveRightKeyAction, names::kTurnAction, names::kLookUpAction,
    names::kTurnDeltaAction, names::kLookUpDeltaAction,
};

// Game thread only.
UObject* camManager = nullptr;
// The camera manager the free camera was turned on for, or null.
UObject* flying = nullptr;
// True while the menu holds the game's custom input blocker.
bool blocking = false;
// Filled once, since a name never leaves the name table.
std::vector<FName> flyNames;
// The controller photo mode was opened on by the menu, or null.
UObject* photoOpenedOn = nullptr;
// The debug camera our speed is on, and its speed from before.
UObject* speedOn = nullptr;
float gameSpeed = 1.0f;
// The climb held on climbOn.
int climbHeld = 0;
UObject* climbOn = nullptr;

UObject* CamManager()
{
    if (!sdk::engine::IsLive(camManager)) {
        camManager = sdk::call::CallGetter(session::PlayerController(), names::kGetCamManager);
    }
    return camManager;
}

std::optional<bool> CallBool(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetBool(names::kReturnValue) : std::nullopt;
}

bool Call(UObject* object, std::string_view function)
{
    if (!object) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params);
}

std::uint8_t* ControllerByte(UObject* controller, std::size_t offset)
{
    return reinterpret_cast<std::uint8_t*>(controller) + offset;
}

float* SpeedOf(UObject* debugCam)
{
    return reinterpret_cast<float*>(reinterpret_cast<std::uint8_t*>(debugCam) + offsets::kDebugCamSpeed);
}

bool Press(UObject* controller, std::string_view function, bool pressed)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(controller), function));
    return params.SetBool(names::kPressed, pressed) && sdk::call::Invoke(controller, params);
}

// The game's player tick moves the debug camera up or down while one of these two flags is held.
void ApplyClimb(UObject* controller, int wanted)
{
    if (climbOn != controller) {
        climbOn = controller;
        climbHeld = 0;
    }
    if (!flying) {
        wanted = 0;
    }
    if (wanted == climbHeld || !controller) {
        return;
    }
    if (Press(controller, names::kDebugCamUp, wanted > 0) && Press(controller, names::kDebugCamDown, wanted < 0)) {
        climbHeld = wanted;
    }
}

const std::vector<FName>& FlyNames()
{
    if (flyNames.empty()) {
        for (const std::string_view action : kFlyActions) {
            if (const std::optional<FName> name = sdk::engine::FindName(action)) {
                flyNames.push_back(*name);
            }
        }
    }
    return flyNames;
}

// The game's own input blocker. Every action but the allowed ones stops reaching Deacon, so he cannot aim, fire,
// swing, reload or switch weapons while the camera flies.
bool BlockCombat(UObject* controller)
{
    const std::vector<FName>& allowed = FlyNames();
    if (!controller || allowed.empty()) {
        return false;
    }
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(controller), names::kEnablePlayerInputBlockerCustom));
    if (!params.SetNameArray(names::kAllowedActions, allowed) || !sdk::call::Invoke(controller, params)) {
        return false;
    }
    blocking = true;
    return true;
}

void UnblockCombat(UObject* controller)
{
    if (!blocking) {
        return;
    }
    // The blocker lives in the game's input mode manager, not on the controller, so any live controller lifts it.
    if (!Call(controller, names::kDisablePlayerInputBlockerCustom)) {
        xt::log::Warn("free camera could not lift the input blocker");
    }
    blocking = false;
}

}

const char* MissingFreeCam()
{
    auto* controllerClass = sdk::reflect::FindClass(names::kBendPlayerController);
    const bool found = sdk::reflect::FindFunction(controllerClass, names::kGetCamManager) &&
                       sdk::reflect::FindFunction(controllerClass, names::kSwitchCameraDebugMode) &&
                       sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendCamManager),
                                                  names::kIsDebugCamActive);
    return found ? nullptr : "Needs BendPlayerController.SwitchCameraDebugMode. Not found in this game build.";
}

const char* MissingFreeCamSpeed()
{
    if (const char* reason = MissingFreeCam()) {
        return reason;
    }
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendCamManager), names::kGetDebugCam)
               ? nullptr
               : "Needs BendCamManager.GetDebugCam. Not found in this game build.";
}

const char* MissingPhotoMode()
{
    auto* controllerClass = sdk::reflect::FindClass(names::kBendPlayerController);
    const bool found = sdk::reflect::FindFunction(controllerClass, names::kTogglePhotoMode) &&
                       sdk::reflect::FindFunction(controllerClass, names::kIsPhotoModeAvailable);
    return found ? nullptr : "Needs BendPlayerController.TogglePhotoMode. Not found in this game build.";
}

bool SetFreeCam(bool on, int climb)
{
    UObject* controller = session::PlayerController();
    UObject* manager = CamManager();
    if (on) {
        if (!manager) {
            return false;
        }
        if (manager == flying) {
            ApplyClimb(controller, climb);
            return true;
        }
        const std::optional<bool> active = CallBool(manager, names::kIsDebugCamActive);
        if (!active) {
            return false;
        }
        if (*active) {
            return true;
        }
        // The game's own debug camera switch. It also stops the player's movement and sends it to the camera.
        if (!Call(controller, names::kSwitchCameraDebugMode) ||
            !CallBool(manager, names::kIsDebugCamActive).value_or(false)) {
            return false;
        }
        flying = manager;
        if (BlockCombat(controller)) {
            xt::log::Info("free camera on");
        } else {
            xt::log::Warn("free camera on, but combat input is not blocked");
        }
        ApplyClimb(controller, climb);
        return true;
    }

    UnblockCombat(controller);
    if (!flying) {
        return true;
    }
    if (flying == manager) {
        // The first step gives the player their movement back. The rest end on the normal camera.
        for (int step = 0; step < kSwitchStepsToOff; ++step) {
            const std::optional<bool> active = CallBool(manager, names::kIsDebugCamActive);
            if (!active) {
                return false;
            }
            if (!*active) {
                break;
            }
            if (!Call(controller, names::kSwitchCameraDebugMode)) {
                return false;
            }
        }
        if (CallBool(manager, names::kIsDebugCamActive).value_or(false)) {
            xt::log::Warn("free camera still on after {} switches", kSwitchStepsToOff);
        }
    }
    flying = nullptr;
    ApplyClimb(controller, 0);
    xt::log::Info("free camera off");
    return true;
}

bool SetFreeCamSpeed(float scale)
{
    const bool restoring = std::fabs(scale - 1.0f) < 0.001f;
    // The camera manager makes its debug camera on first ask and keeps it, so this finds the one that flies.
    UObject* debugCam = restoring ? nullptr : sdk::call::CallGetter(CamManager(), names::kGetDebugCam);
    if (speedOn && speedOn != debugCam) {
        if (sdk::engine::IsLive(speedOn)) {
            *SpeedOf(speedOn) = gameSpeed;
            xt::log::Info("free camera speed back to {}", gameSpeed);
        }
        speedOn = nullptr;
    }
    if (restoring) {
        return true;
    }
    if (!debugCam) {
        return false;
    }
    float* speed = SpeedOf(debugCam);
    if (speedOn != debugCam) {
        speedOn = debugCam;
        gameSpeed = *speed;
    }
    if (*speed != gameSpeed * scale) {
        *speed = gameSpeed * scale;
        xt::log::Info("free camera speed {}x", scale);
    }
    return true;
}

const char* TogglePhotoMode()
{
    UObject* controller = session::PlayerController();
    if (!controller) {
        return "No player yet.";
    }
    if (*ControllerByte(controller, offsets::kPhotoModeOpen) != 0) {
        if (controller != photoOpenedOn) {
            return "Close it from the game.";
        }
        if (!Call(controller, names::kTogglePhotoMode)) {
            return "Could not close photo mode.";
        }
        photoOpenedOn = nullptr;
        xt::log::Info("photo mode closed");
        return nullptr;
    }

    // Missions clear this flag to turn photo mode off. It is lifted only for this check and put back right away,
    // since nothing but the check reads it.
    std::uint8_t* allowed = ControllerByte(controller, offsets::kPhotoModeAllowed);
    const std::uint8_t wasAllowed = *allowed;
    *allowed = 1;
    const bool available = CallBool(controller, names::kIsPhotoModeAvailable).value_or(false);
    const bool opened = available && Call(controller, names::kTogglePhotoMode);
    *allowed = wasAllowed;
    if (!opened) {
        return "Not available right now.";
    }
    photoOpenedOn = controller;
    xt::log::Info("photo mode opened{}", wasAllowed ? "" : " past a mission lock");
    return nullptr;
}

}
