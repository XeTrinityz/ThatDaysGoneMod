#include "game/player_grapple.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <chrono>

namespace tdgm::game::player_grapple {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

// The break waits for the button mash to start, so the grab is fully set up. This is the cap on that wait.
constexpr auto kEscapeDelay = std::chrono::milliseconds(300);

// The game picks the break out animation by the mash result. A low one picks a lethal animation, so the win is full.
constexpr float kWonMash = 1.0f;

// Game thread only. The attack manager of the grab being watched, when it started, and whether it was broken.
UObject* grabbedManager = nullptr;
Clock::time_point grabbedSince{};
bool escaped = false;

UObject* AttackManager()
{
    return sdk::reflect::ReadObject(session::Pawn(), names::kAttackManager);
}

// The button mash of the grab. Null before it starts.
UObject* ButtonEvent()
{
    return sdk::reflect::ReadObject(session::PlayerController(), names::kCurrentGrappleButtonEvent);
}

}

const char* MissingAutoEscape()
{
    sdk::ue::UClass* manager = sdk::reflect::FindClass(names::kBendAttackManager);
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPawn), names::kAttackManager) &&
                   sdk::reflect::FindProperty(manager, names::kIsBeingGrappled) &&
                   sdk::reflect::FindFunction(manager, names::kAttemptToBreakOutOfGrapple) &&
                   sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPlayerController),
                                              names::kCurrentGrappleButtonEvent) &&
                   sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGrappleButtonPressEvent),
                                              names::kCompletionPercent)
               ? nullptr
               : "Needs BendAttackManager.AttemptToBreakOutOfGrapple. Not found in this game build.";
}

bool SetAutoEscape(bool on)
{
    if (!on) {
        grabbedManager = nullptr;
        return true;
    }
    UObject* manager = AttackManager();
    const auto grabbed = sdk::reflect::ReadBool(manager, names::kIsBeingGrappled);
    if (!grabbed) {
        return false;
    }
    if (!*grabbed) {
        grabbedManager = nullptr;
        return true;
    }
    const auto now = Clock::now();
    if (grabbedManager != manager) {
        grabbedManager = manager;
        grabbedSince = now;
        escaped = false;
    }
    // The break reads the mash through the button event when there is one, so it must show a win too.
    UObject* mash = ButtonEvent();
    if (mash) {
        sdk::reflect::WriteFloat(mash, names::kCompletionPercent, kWonMash);
    }
    if (escaped || (!mash && now - grabbedSince < kEscapeDelay)) {
        return true;
    }
    // The game's own success path. It does nothing once the grab is already broken or lost.
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kAttemptToBreakOutOfGrapple));
    if (!params.SetFloat(names::kDefaultCompletionPercent, kWonMash) || !sdk::call::Invoke(manager, params)) {
        return false;
    }
    escaped = true;
    xt::log::Info("auto escape: broke out of a grab, mash {}", mash ? "shown as won" : "not started");
    return true;
}

bool InGrab()
{
    UObject* pawn = session::Pawn();
    return sdk::reflect::ReadBool(sdk::reflect::ReadObject(pawn, names::kAttackManager), names::kIsBeingGrappled)
               .value_or(false) ||
           sdk::reflect::ReadBool(pawn, names::kWillDieFromGrapple).value_or(false);
}

}
