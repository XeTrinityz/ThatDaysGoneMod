#include "game/teleport_land.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "xt/features/game.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <numbers>
#include <string_view>
#include <utility>

namespace tdgm::game::teleport_land {
namespace {

namespace names = sdk::names;
using sdk::ue::FRotator;
using sdk::ue::FVector;
using sdk::ue::UObject;

using Clock = std::chrono::steady_clock;

// The bike's origin sits low, so it needs less lift than the pawn.
constexpr float kBikeLift = 60.0f;
constexpr float kTraceBottom = -500000.0f;
// How long to wait in the air for the ground under a far target to stream in.
constexpr auto kLandTimeout = std::chrono::seconds(10);
// A near search first traces from this far over the target height, which keeps a bridge or a roof overhead out.
constexpr float kNearAbove = 300.0f;
// A trace that starts inside a rock hits right where it starts.
constexpr float kInside = 1.0f;
// A brought bike only lands on ground a few metres from the rider's own, so it never ends up on a hill above them.
constexpr Band kBikeBand{200.0f, 300.0f};
// Ground under a target this close to where the trip starts is loaded already. Centimetres.
constexpr float kLoadedReach = 30000.0f;
// The room a jump up or down needs over the ground it lands on.
constexpr float kHeadroom = 200.0f;
// A room check starts this far over the ground, so it does not touch the ground itself.
constexpr float kOverGround = 10.0f;
// How far under the mover's origin the ground it stands on is looked for.
constexpr float kFloorReach = 300.0f;

// The trip waiting for the ground. Game thread only.
struct Pending {
    Trip trip;
    Clock::time_point deadline;
};
std::optional<Pending> pending;

// Clears what the actor built up while it was held in the air, so it does not land at falling speed.
void StopMotion(UObject* actor, bool riding)
{
    if (riding) {
        UObject* root = sdk::call::CallGetter(actor, names::kGetRootComponent);
        if (!root) {
            return;
        }
        for (const auto [function, param] : {std::pair{names::kSetPhysicsLinearVelocity, names::kNewVel},
                                             std::pair{names::kSetPhysicsAngularVelocity, names::kNewAngVel}}) {
            sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(root), function));
            if (params.SetVector(param, FVector{})) {
                sdk::call::Invoke(root, params);
            }
        }
        return;
    }
    if (UObject* movement = sdk::call::CallGetter(actor, names::kGetMovementComponent)) {
        for (const std::string_view axis : {names::kVectorX, names::kVectorY, names::kVectorZ}) {
            const std::array path{names::kVelocity, axis};
            sdk::reflect::WriteFloat(movement, path, 0.0f);
        }
    }
}

// The highest blocking point under x, y between top and bottom. Empty while nothing there has collision.
std::optional<FVector> Ground(float x, float y, float top, float bottom = kTraceBottom)
{
    return Trace(FVector{x, y, top}, FVector{x, y, bottom});
}

// Like Ground, but a trace that started inside something solid found no ground.
std::optional<FVector> GroundOutside(float x, float y, float top, float bottom)
{
    const auto hit = Ground(x, y, top, bottom);
    return hit && hit->z < top - kInside ? hit : std::nullopt;
}

struct Found {
    FVector at;
    // Which trace found it, for the log.
    const char* trace;
};

// Ground close to height z, within the band.
std::optional<Found> NearGround(float x, float y, float z, const Band& band)
{
    const float low = z + kNearAbove;
    const float bottom = z - kNearAbove - band.drop;
    if (const auto ground = GroundOutside(x, y, low, bottom)) {
        return Found{*ground, "low"};
    }
    // Uphill the low trace starts inside the hill and misses it.
    if (const auto ground = GroundOutside(x, y, low + band.climb, bottom)) {
        return Found{*ground, "climb"};
    }
    return std::nullopt;
}

// With a band, ground close to height z comes first. Then the highest ground below top. Then the highest ground of
// all, for a target that sits under the ground, as some map markers do.
std::optional<Found> FindGround(float x, float y, float z, const std::optional<Band>& band, float top)
{
    if (band) {
        if (const auto ground = NearGround(x, y, z, *band)) {
            return ground;
        }
    }
    if (const auto ground = Ground(x, y, top)) {
        return Found{*ground, top < kTraceTop ? "near" : "high"};
    }
    if (top < kTraceTop) {
        if (const auto ground = Ground(x, y, kTraceTop)) {
            return Found{*ground, "high"};
        }
    }
    return std::nullopt;
}

// Puts the mover on the ground found for the trip, and the bike beside the rider when it comes along.
void LandOn(const Trip& trip, const Found& ground)
{
    const FVector spot{ground.at.x, ground.at.y, ground.at.z + (trip.riding ? kBikeLift : kGroundLift)};
    const bool moved = TeleportActor(trip.mover, spot, trip.yaw);
    StopMotion(trip.mover, trip.riding);
    xt::log::Info("{} landing at {:.0f} {:.0f} {:.0f}, {} trace: {}", trip.what, spot.x, spot.y, spot.z, ground.trace,
                    moved ? "ok" : "failed");
    UObject* bike = session::Bike();
    if (moved && !trip.riding && trip.bringBike && bike && bike != session::Pawn() &&
        !PlaceBike(bike, spot, trip.yaw)) {
        xt::log::Warn("bike was left behind");
    }
}

// Runs once a frame until the ground under the target has collision, holding the player in the air meanwhile.
void Land()
{
    if (!pending || !sdk::engine::IsLive(pending->trip.mover)) {
        pending.reset();
        return;
    }
    const Trip& trip = pending->trip;
    if (const auto ground = FindGround(trip.target.x, trip.target.y, trip.target.z, trip.band, trip.top)) {
        LandOn(trip, *ground);
        pending.reset();
        return;
    }
    if (Clock::now() > pending->deadline) {
        TeleportActor(trip.mover, trip.from.at, trip.from.yaw);
        StopMotion(trip.mover, trip.riding);
        xt::log::Warn("no ground under the {} after {}s, sent back", trip.what, kLandTimeout.count());
        pending.reset();
        return;
    }
    TeleportActor(trip.mover, trip.target, trip.yaw);
    StopMotion(trip.mover, trip.riding);
    xt::game::Post(Land);
}

}

std::optional<FVector> Trace(const FVector& start, const FVector& end)
{
    UObject* pawn = session::Pawn();
    UObject* library = sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kKismetSystemLibrary));
    if (!pawn || !library) {
        return std::nullopt;
    }
    const std::array<UObject*, 2> ignore{pawn, session::Bike()};
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(library), names::kLineTraceSingle));
    // The zeroed buffer leaves the channel on Visibility, which the terrain blocks, and debug drawing off.
    const bool ready = params.SetUObject(names::kWorldContextObject, pawn) && params.SetVector(names::kStart, start) &&
                       params.SetVector(names::kEnd, end) && params.SetObjectArray(names::kActorsToIgnore, ignore) &&
                       params.SetBool(names::kIgnoreSelf, true);
    if (!ready || !sdk::call::Invoke(library, params) || !params.GetBool(names::kReturnValue).value_or(false)) {
        return std::nullopt;
    }
    return params.GetVector(names::kOutHit, names::kHitResult, names::kImpactPoint);
}

float FloorUnder(const FVector& at, bool riding)
{
    const float lift = riding ? kBikeLift : kGroundLift;
    // In the air, the floor is where the mover would stand.
    const auto ground = GroundOutside(at.x, at.y, at.z, at.z - lift - kFloorReach);
    return ground ? ground->z : at.z - lift;
}

std::optional<FVector> NextGround(float x, float y, float floor, float reach, bool up)
{
    const float sign = up ? 1.0f : -1.0f;
    // Ground nearer the floor than the headroom is a step you can climb, or has the floor itself too close over it.
    // Every trace starts at least that far from the floor, so it can never land back on it.
    const int windows = static_cast<int>(std::ceil((reach - kHeadroom) / kHeadroom));
    for (int i = 0; i < windows; ++i) {
        const float nearEdge = floor + sign * kHeadroom * static_cast<float>(i + 1);
        const float farEdge = floor + sign * std::min(kHeadroom * static_cast<float>(i + 2), reach);
        // Each window is traced down from its top and is no taller than the headroom. So ground with room over it is
        // always under the open top of some window, and is never skipped.
        const auto ground = GroundOutside(x, y, std::max(nearEdge, farEdge), std::min(nearEdge, farEdge));
        if (ground && !Trace(FVector{x, y, ground->z + kOverGround}, FVector{x, y, ground->z + kHeadroom})) {
            return ground;
        }
    }
    return std::nullopt;
}

bool PlaceBike(UObject* bike, const FVector& pawnAt, float yawDegrees)
{
    if (!bike || bike == session::Pawn()) {
        return false;
    }
    const float yaw = yawDegrees * std::numbers::pi_v<float> / 180.0f;
    const float riderGround = pawnAt.z - kGroundLift;
    FVector side{pawnAt.x - std::sin(yaw) * kBikeSide, pawnAt.y + std::cos(yaw) * kBikeSide, riderGround + kBikeLift};
    // Without ground near the rider's height beside them, the bike tries that height. TeleportTo refuses a spot it does
    // not fit.
    const auto ground = NearGround(side.x, side.y, riderGround, kBikeBand);
    if (ground) {
        side.z = ground->at.z + kBikeLift;
    }
    if (!TeleportActor(bike, side, yawDegrees)) {
        xt::log::Warn("no spot for the bike near {:.0f} {:.0f} {:.0f}, left it where it was", pawnAt.x, pawnAt.y,
                        pawnAt.z);
        return false;
    }
    StopMotion(bike, true);
    xt::log::Info("bike placed at {:.0f} {:.0f} {:.0f}, {}", side.x, side.y, side.z,
                    ground ? std::string_view(ground->trace) : std::string_view("rider's ground"));
    return true;
}

bool TeleportActor(UObject* actor, const FVector& location, float yaw)
{
    if (!actor) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kTeleportTo));
    if (!params.SetVector(names::kDestLocation, location) ||
        !params.SetRotator(names::kDestRotation, FRotator{0.0f, yaw, 0.0f}) || !sdk::call::Invoke(actor, params)) {
        return false;
    }
    // TeleportTo refuses a spot it cannot fit the actor into.
    const bool moved = params.GetBool(names::kReturnValue).value_or(false);
    if (!moved) {
        xt::log::Warn("teleport of {} refused at {:.0f} {:.0f} {:.0f}", sdk::engine::ObjectName(actor), location.x,
                        location.y, location.z);
    }
    return moved;
}

bool Start(const Trip& trip)
{
    xt::log::Info("{} at {:.0f} {:.0f} {:.0f}, {}", trip.what, trip.target.x, trip.target.y, trip.target.z,
                    trip.riding ? "riding" : "on foot");
    if (const auto ground = FindGround(trip.target.x, trip.target.y, trip.target.z, trip.band, trip.top)) {
        pending.reset();
        LandOn(trip, *ground);
        return true;
    }
    // Close by, the ground has collision already. No ground there means nothing to stand on.
    const float dx = trip.target.x - trip.from.at.x;
    const float dy = trip.target.y - trip.from.at.y;
    if (dx * dx + dy * dy < kLoadedReach * kLoadedReach) {
        xt::log::Warn("no ground under the {} close by, not moved", trip.what);
        return false;
    }
    const bool waiting = pending.has_value();
    pending = Pending{trip, Clock::now() + kLandTimeout};
    // A trip already in the air has a Land queued, which picks up the new target.
    if (!waiting) {
        Land();
    }
    return true;
}

std::optional<Spot> InAirFrom()
{
    return pending ? std::optional<Spot>(pending->trip.from) : std::nullopt;
}

void Cancel()
{
    pending.reset();
}

}
