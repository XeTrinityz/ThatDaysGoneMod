#include "game/hud.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::hud {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Game thread only.
UObject* hud = nullptr;
UObject* appliedTo = nullptr;
bool appliedHidden = false;

UObject* Hud()
{
    if (!sdk::engine::IsLive(hud)) {
        hud = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kBendHUD));
    }
    return hud;
}

}

const char* MissingHideHud()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendHUD), names::kSetHudVisible)
               ? nullptr
               : "Needs BendHUD.SetHudVisible. Not found in this game build.";
}

bool SetHidden(bool hidden)
{
    UObject* target = Hud();
    if (!target) {
        return !hidden;
    }
    // The same switch the Game/Hud/Visible debug variable flips. It also refreshes a widget, so it is not
    // called again while nothing changed.
    if (target == appliedTo && hidden == appliedHidden) {
        return true;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(target), names::kSetHudVisible));
    if (!params.SetBool(names::kIsVisible, !hidden) || !sdk::call::Invoke(target, params)) {
        return false;
    }
    appliedTo = target;
    appliedHidden = hidden;
    xt::log::Info("HUD {}", hidden ? "hidden" : "shown");
    return true;
}

}
