#include "game/combat_damage.h"

#include "xt/core/hooks.h"
#include "xt/core/log.h"
#include "game/session.h"
#include "game/threats_kill.h"
#include "sdk/engine.h"
#include "sdk/offsets.h"
#include "sdk/ue.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <vector>

namespace tdgm::game::combat_damage {
namespace {

using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

// Same reach as One-Hit Kills, far enough to cover a scoped shot.
constexpr float kReachMetres = 300.0f;
constexpr auto kRescan = std::chrono::milliseconds(500);

// BendPawn::TakeDamage. Every NPC and the player's own TakeDamage end here before health drops. The difficulty
// data's PlayerDamageDealtMultiplier only reaches the Blueprint ModifyDamage event and never health, so the hit itself
// is scaled.
using TakeDamageFn = float (*)(UObject* pawn, float damage, const void* event, UObject* instigator, UObject* causer);

TakeDamageFn realTakeDamage = nullptr;
std::atomic<float> activeScale = 1.0f;

// Game thread only, as are the detour's calls.
bool hooked = false;
bool hookFailed = false;
std::vector<UObject*> hostile;
UObject* playerController = nullptr;
Clock::time_point nextScan{};

// Only pointers are compared here. A freed pawn drops out of the list on the next scan.
bool PlayerHitOnEnemy(const UObject* pawn, const UObject* instigator)
{
    return instigator && instigator == playerController && std::ranges::find(hostile, pawn) != hostile.end();
}

float TakeDamageDetour(UObject* pawn, float damage, const void* event, UObject* instigator, UObject* causer)
{
    xt::hooks::Guard guard;
    const float scale = activeScale.load(std::memory_order_relaxed);
    if (scale != 1.0f && damage > 0.0f && PlayerHitOnEnemy(pawn, instigator)) {
        damage *= scale;
    }
    return realTakeDamage(pawn, damage, event, instigator, causer);
}

void* Target()
{
    return reinterpret_cast<void*>(sdk::engine::Resolve(sdk::offsets::kPawnTakeDamage).address);
}

bool Install()
{
    if (hooked || hookFailed) {
        return hooked;
    }
    void* target = Target();
    hooked = target && xt::hooks::Create("PawnTakeDamage", target, &TakeDamageDetour, &realTakeDamage);
    hookFailed = !hooked;
    if (hookFailed) {
        xt::log::Error("damage multiplier: hook failed, it stays off until restart");
    }
    return hooked;
}

void Stop()
{
    activeScale = 1.0f;
    hostile.clear();
    playerController = nullptr;
    nextScan = {};
}

}

const char* MissingDamageScale()
{
    return Target() ? nullptr : "Needs the pawn's TakeDamage. Not found in this game build.";
}

bool SetDamageScale(float scale)
{
    if (std::fabs(scale - 1.0f) < 0.01f) {
        Stop();
        return true;
    }
    UObject* player = session::Pawn();
    UObject* controller = session::PlayerController();
    if (!player || !controller || !Install()) {
        return false;
    }
    playerController = controller;
    const auto now = Clock::now();
    if (now >= nextScan) {
        nextScan = now + kRescan;
        hostile = threats_kill::NearbyEnemies(kReachMetres);
        std::erase(hostile, player);
    }
    if (activeScale.exchange(scale) != scale) {
        xt::log::Info("damage multiplier {:.1f}x", scale);
    }
    return true;
}

}
