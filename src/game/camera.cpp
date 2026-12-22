#include "game/camera.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::camera {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Game thread only.
UObject* camManager = nullptr;
float loggedFov = 0.0f;

UObject* CamManager()
{
    if (!sdk::engine::IsLive(camManager)) {
        camManager = sdk::call::CallGetter(session::PlayerController(), names::kGetCamManager);
    }
    return camManager;
}

}

const char* MissingFov()
{
    auto* managerClass = sdk::reflect::FindClass(names::kBendCamManager);
    const bool found =
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPlayerController), names::kGetCamManager) &&
        sdk::reflect::FindFunction(managerClass, names::kOverrideFOV) &&
        sdk::reflect::FindFunction(managerClass, names::kCancelOverrideFOV);
    return found ? nullptr : "Needs BendCamManager.OverrideFOV. Not found in this game build.";
}

bool SetFov(float degrees)
{
    UObject* manager = CamManager();
    if (!manager) {
        return false;
    }
    // Applied every frame while set, so the override comes back if the game cancels it, for example when aiming.
    const bool cancel = degrees <= 0.0f;
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), cancel ? names::kCancelOverrideFOV : names::kOverrideFOV));
    if ((!cancel && !params.SetFloat(names::kFOV, degrees)) || !sdk::call::Invoke(manager, params)) {
        return false;
    }
    if (degrees != loggedFov) {
        loggedFov = degrees;
        if (cancel) {
            xt::log::Info("field of view back to the game");
        } else {
            xt::log::Info("field of view {}", degrees);
        }
    }
    return true;
}

}
