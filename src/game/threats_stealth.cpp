#include "game/threats_stealth.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/threats.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace tdgm::game::threats_stealth {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// New crowd groups start without the ignore flag, and an NPC you hit notices you again, so both are redone this
// often.
constexpr auto kRefreshInterval = std::chrono::seconds(2);

// Game thread only.
UObject* crowd = nullptr;
UObject* aiManager = nullptr;
// The pawn and crowd manager our ignore flags were set on, or null.
UObject* hiddenPawn = nullptr;
UObject* ignoringCrowd = nullptr;
// The engine flag as it was before we set it, while we hold it.
std::optional<std::uint8_t> savedIgnore;
std::chrono::steady_clock::time_point nextRefresh{};

// The engine's AIIgnorePlayers flag. While it is set, NPC sight and hearing skip every pawn a player controls.
std::uint8_t* IgnorePlayers()
{
    return reinterpret_cast<std::uint8_t*>(sdk::engine::Resolve(sdk::offsets::kAIIgnorePlayers).address);
}

sdk::ue::UFunction* HideFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPawn), names::kForceHiddenFromCrowd);
}

sdk::ue::UFunction* IgnoreAllFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kCrowdManagerActor),
                                      names::kAllGroupsForceIgnoreAll);
}

sdk::ue::UFunction* ResetFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendAIController), names::kResetDetection);
}

// The pawn's own vote in its hidden from crowd state. Other votes, such as a cutscene's, are kept apart by the game.
bool SetHidden(UObject* pawn, bool hidden)
{
    sdk::call::Params params(HideFunction());
    return params.SetBool(names::kHiddenFromCrowd, hidden) && sdk::call::Invoke(pawn, params);
}

// Sets the ignore flag on every crowd group that exists now.
bool SetIgnoreAll(UObject* actor, bool force)
{
    sdk::call::Params params(IgnoreAllFunction());
    return params.SetBool(names::kForce, force) && sdk::call::Invoke(actor, params);
}

using SetFlag = bool (*)(UObject*, bool);

// Clears a flag on the object it was set on. An object that has died needs nothing.
bool Release(UObject*& setOn, SetFlag set)
{
    if (setOn && sdk::engine::IsLive(setOn) && !set(setOn, false)) {
        return false;
    }
    setOn = nullptr;
    return true;
}

// Sets a flag and remembers where. A new object, as after a respawn or a load, has the old one cleared first.
bool Hold(UObject*& setOn, UObject* current, SetFlag set)
{
    if (setOn != current && !Release(setOn, set)) {
        return false;
    }
    if (!set(current, true)) {
        return false;
    }
    setOn = current;
    return true;
}

bool HoldIgnorePlayers()
{
    std::uint8_t* flag = IgnorePlayers();
    if (!flag) {
        return false;
    }
    if (!savedIgnore) {
        savedIgnore = *flag;
    }
    *flag = 1;
    return true;
}

void ReleaseIgnorePlayers()
{
    std::uint8_t* flag = IgnorePlayers();
    if (flag && savedIgnore) {
        *flag = *savedIgnore;
    }
    savedIgnore.reset();
}

bool Holding()
{
    return savedIgnore || hiddenPawn || ignoringCrowd;
}

// Every NPC that knows about the player drops it, so one already in a fight stops tracking you.
void ForgetPlayer(UObject* ai, UObject* pawn)
{
    const auto npcs = sdk::reflect::ReadArray(ai, names::kNPCs);
    if (!npcs || !npcs->holdsObjects) {
        return;
    }
    // Copied first, since a reset runs game code that may change the list.
    std::vector<UObject*> controllers;
    controllers.reserve(static_cast<std::size_t>(npcs->count));
    for (std::int32_t i = 0; i < npcs->count; ++i) {
        controllers.push_back(npcs->ObjectAt(i));
    }
    const sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendAIController);
    for (UObject* controller : controllers) {
        if (!sdk::engine::IsLive(controller) || !sdk::reflect::IsA(controller, type)) {
            continue;
        }
        sdk::call::Params params(ResetFunction());
        if (params.SetUObject(names::kDude, pawn)) {
            sdk::call::Invoke(controller, params);
        }
    }
}

}

const char* MissingInvisible()
{
    if (!IgnorePlayers()) {
        return "Needs the engine's AIIgnorePlayers flag. Not found in this game build.";
    }
    if (!ResetFunction()) {
        return "Needs BendAIController.ResetDetection. Not found in this game build.";
    }
    if (!HideFunction()) {
        return "Needs BendPawn.ForceHiddenFromCrowd. Not found in this game build.";
    }
    return IgnoreAllFunction() ? nullptr
                               : "Needs CrowdManagerActor.AllGroups_ForceIgnoreAll. Not found in this game build.";
}

bool SetInvisible(bool on)
{
    if (!on) {
        const bool wasOn = Holding();
        ReleaseIgnorePlayers();
        // The game has no getter for the crowd flags. Both are off unless a mission sets them, so off is put back.
        if (!Release(hiddenPawn, SetHidden) || !Release(ignoringCrowd, SetIgnoreAll)) {
            return false;
        }
        nextRefresh = {};
        if (wasOn) {
            xt::log::Info("enemies notice the player again");
        }
        return true;
    }
    UObject* pawn = session::Pawn();
    UObject* ai = threats::Live(aiManager, names::kBendAIManager);
    UObject* actor = threats::Live(crowd, names::kCrowdManagerActor);
    // True while anything is held, so a toggle turned off before the rest is set still puts it back.
    if (!pawn || !ai || !actor || !HoldIgnorePlayers()) {
        return Holding();
    }
    const auto now = std::chrono::steady_clock::now();
    if (pawn == hiddenPawn && actor == ignoringCrowd && now < nextRefresh) {
        return true;
    }
    const bool first = !hiddenPawn && !ignoringCrowd;
    if (!Hold(hiddenPawn, pawn, SetHidden) || !Hold(ignoringCrowd, actor, SetIgnoreAll)) {
        return Holding();
    }
    ForgetPlayer(ai, pawn);
    nextRefresh = now + kRefreshInterval;
    if (first) {
        xt::log::Info("enemies ignore the player");
    }
    return true;
}

}
