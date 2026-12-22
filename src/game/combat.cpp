#include "game/combat.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/threats_kill.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::combat {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

// Far enough to cover a scoped shot.
constexpr float kReachMetres = 300.0f;
// New enemies are picked up this often. Pawns already found are checked every frame.
constexpr auto kRescan = std::chrono::milliseconds(500);
// The finishing blow is this many times the pawn's max health, so armour that scales damage down still kills.
constexpr float kFinishScale = 100.0f;

// An actor whose time was stopped, and the dilation it had before.
struct Stopped {
    UObject* actor = nullptr;
    float dilation = 1.0f;
};

// A frozen pawn and its AI controller. The controller ticks on its own, so without it the AI still thinks and fires.
struct Frozen {
    Stopped pawn;
    Stopped brain;
};

// A hostile pawn and its health when last seen.
struct Watched {
    UObject* pawn;
    float health;
};

// Game thread only. Pointers are checked with IsLive before each use, since the game frees pawns on its own.
std::vector<Frozen> frozen;
Clock::time_point nextFreezeScan{};
std::vector<Watched> watched;
Clock::time_point nextWatchScan{};

bool HasProperty(std::string_view type, std::string_view property)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(type), property) != nullptr;
}

bool HasFunction(std::string_view type, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(type), function) != nullptr;
}

bool Alive(const UObject* pawn)
{
    return sdk::engine::IsLive(pawn) && sdk::reflect::ReadFloat(pawn, names::kHealth).value_or(0.0f) > 0.0f;
}

// True once the wait has passed, and starts the next one.
bool Due(Clock::time_point& next)
{
    const auto now = Clock::now();
    if (now < next) {
        return false;
    }
    next = now + kRescan;
    return true;
}

// The actor and every component on it skip their tick while the dilation is 0.
std::optional<Stopped> Stop(UObject* actor)
{
    const auto dilation = actor ? sdk::reflect::ReadFloat(actor, names::kCustomTimeDilation) : std::nullopt;
    if (!dilation || !sdk::reflect::WriteFloat(actor, names::kCustomTimeDilation, 0.0f)) {
        return std::nullopt;
    }
    return Stopped{actor, *dilation};
}

// The game can set the time again, so a frozen actor is stopped again on each scan.
void Hold(const Stopped& stopped)
{
    if (sdk::engine::IsLive(stopped.actor) &&
        sdk::reflect::ReadFloat(stopped.actor, names::kCustomTimeDilation).value_or(0.0f) != 0.0f) {
        sdk::reflect::WriteFloat(stopped.actor, names::kCustomTimeDilation, 0.0f);
    }
}

// Only a time still at 0 is ours to put back. A freed slot fails the live check, and a new actor in it has its own
// time.
void Resume(const Stopped& stopped)
{
    if (sdk::engine::IsLive(stopped.actor) &&
        sdk::reflect::ReadFloat(stopped.actor, names::kCustomTimeDilation) == 0.0f) {
        sdk::reflect::WriteFloat(stopped.actor, names::kCustomTimeDilation, stopped.dilation);
    }
}

void Resume(const Frozen& entry)
{
    Resume(entry.pawn);
    Resume(entry.brain);
}

// Damage through GameplayStatics.ApplyDamage goes through the pawn's own TakeDamage. A pawn the game keeps alive for
// a mission is held at 1 health there, as with any other hit, and the kill counts as the player's. The weapon in hand
// is the causer, so the kill is filed under it as the hit was.
bool Finish(UObject* pawn, UObject* controller, UObject* player)
{
    sdk::ue::UClass* statics = sdk::reflect::FindClass(names::kGameplayStatics);
    sdk::call::Params params(sdk::reflect::FindFunction(statics, names::kApplyDamage));
    const float max = sdk::reflect::ReadFloat(pawn, names::kMaxHealth).value_or(0.0f);
    UObject* weapon = weapons_kit::WeaponInHand();
    return max > 0.0f && params.SetUObject(names::kDamagedActor, pawn) &&
           params.SetFloat(names::kBaseDamage, max * kFinishScale) &&
           params.SetUObject(names::kEventInstigator, controller) &&
           params.SetUObject(names::kDamageCauser, weapon ? weapon : player) &&
           sdk::call::Invoke(sdk::reflect::DefaultObject(statics), params);
}

}

const char* MissingFreezeEnemies()
{
    const bool found = HasFunction(names::kBendAIManager, names::kGetEnemiesWithinRadius) &&
                       HasProperty(names::kActor, names::kCustomTimeDilation) &&
                       HasProperty(names::kPawn, names::kController) && HasProperty(names::kBendPawn, names::kHealth);
    return found ? nullptr
                 : "Needs Actor.CustomTimeDilation and BendAIManager.GetEnemiesWithinRadius. Not found in this game "
                   "build.";
}

const char* MissingOneHitKill()
{
    const bool found = HasFunction(names::kBendAIManager, names::kGetEnemiesWithinRadius) &&
                       HasFunction(names::kGameplayStatics, names::kApplyDamage) &&
                       HasProperty(names::kPawn, names::kLastHitBy) && HasProperty(names::kBendPawn, names::kHealth) &&
                       HasProperty(names::kBendPawn, names::kMaxHealth);
    return found ? nullptr
                 : "Needs GameplayStatics.ApplyDamage and Pawn.LastHitBy. Not found in this game build.";
}

bool SetFreezeEnemies(bool on)
{
    if (!on) {
        for (const Frozen& entry : frozen) {
            Resume(entry);
        }
        if (!frozen.empty()) {
            xt::log::Info("freeze enemies off, {} pawns let go", frozen.size());
        }
        frozen.clear();
        nextFreezeScan = {};
        return true;
    }
    UObject* player = session::Pawn();
    if (!player) {
        return false;
    }
    // A pawn that died gets its time back at once, so its death animation and ragdoll play.
    std::erase_if(frozen, [](const Frozen& entry) {
        if (Alive(entry.pawn.actor)) {
            return false;
        }
        Resume(entry);
        return true;
    });
    if (!Due(nextFreezeScan)) {
        return true;
    }
    std::size_t added = 0;
    for (UObject* pawn : threats_kill::NearbyEnemies(kReachMetres)) {
        if (pawn == player || !Alive(pawn)) {
            continue;
        }
        const auto known = std::ranges::find(frozen, pawn, [](const Frozen& entry) { return entry.pawn.actor; });
        if (known != frozen.end()) {
            Hold(known->pawn);
            Hold(known->brain);
            continue;
        }
        const auto stopped = Stop(pawn);
        if (!stopped) {
            continue;
        }
        UObject* brain = sdk::reflect::ReadObject(pawn, names::kController);
        frozen.push_back({*stopped, Stop(brain).value_or(Stopped{})});
        ++added;
    }
    if (added > 0) {
        xt::log::Info("froze {} enemies, {} held", added, frozen.size());
    }
    return true;
}

bool SetOneHitKill(bool on)
{
    if (!on) {
        watched.clear();
        nextWatchScan = {};
        return true;
    }
    UObject* player = session::Pawn();
    UObject* controller = session::PlayerController();
    if (!player || !controller) {
        return false;
    }
    if (Due(nextWatchScan)) {
        for (UObject* pawn : threats_kill::NearbyEnemies(kReachMetres)) {
            if (pawn != player && Alive(pawn) && std::ranges::find(watched, pawn, &Watched::pawn) == watched.end()) {
                watched.push_back({pawn, *sdk::reflect::ReadFloat(pawn, names::kHealth)});
            }
        }
    }
    std::erase_if(watched, [controller, player](Watched& entry) {
        if (!Alive(entry.pawn)) {
            return true;
        }
        const float health = *sdk::reflect::ReadFloat(entry.pawn, names::kHealth);
        // LastHitBy is set on every hit, so a drop from anyone but the player is left alone.
        if (health < entry.health && sdk::reflect::ReadObject(entry.pawn, names::kLastHitBy) == controller) {
            Finish(entry.pawn, controller, player);
        }
        entry.health = sdk::reflect::ReadFloat(entry.pawn, names::kHealth).value_or(0.0f);
        return entry.health <= 0.0f;
    });
    return true;
}

}
