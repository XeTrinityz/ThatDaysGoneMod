#include "game/teleport.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/teleport_land.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cmath>
#include <numbers>
#include <string_view>

namespace tdgm::game::teleport {
namespace {

namespace names = sdk::names;
using sdk::ue::FRotator;
using sdk::ue::FVector;
using sdk::ue::UObject;
using teleport_land::kBikeSide;
using teleport_land::kGroundLift;
using teleport_land::kTraceTop;
using teleport_land::Spot;
using teleport_land::TeleportActor;

// How far the camera looks for an aim point, a kilometre.
constexpr float kAimReach = 100000.0f;
// The aim point is pulled back toward the camera by this much, so a wall hit lands in front of the wall.
constexpr float kAimBack = 100.0f;
// How much higher or lower the ground under a jump may be, per unit of jump distance.
constexpr float kJumpClimb = 0.5f;
constexpr float kJumpDrop = 1.0f;
// Facing a wall or an edge, nothing is right over or under you, so Jump Up and Jump Down also try this far ahead.
constexpr float kJumpAhead = 150.0f;
// An objective this near the bike on both axes rides on it.
constexpr float kOnBike = 300.0f;

// Game thread only. The map actor, found once and kept while it lives.
UObject* map = nullptr;

// Where the last move started. Game thread only.
std::optional<Spot> back;

// What moves the player. The bike while riding, the pawn on foot.
struct Mover {
    UObject* actor;
    bool riding;
    FVector at;
    float yaw;
};

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

float Radians(float degrees)
{
    return degrees * std::numbers::pi_v<float> / 180.0f;
}

UObject* Map()
{
    if (!sdk::engine::IsLive(map)) {
        map = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kMap3D));
        xt::log::Info("map {}", map ? sdk::engine::ObjectName(map) : std::string("not found"));
    }
    return map;
}

std::optional<FVector> CallVectorGetter(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

std::optional<FRotator> CallRotatorGetter(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetRotator(names::kReturnValue) : std::nullopt;
}

// A cleared marker keeps its old end location but drops its route, so the route says whether it is live.
bool HasRoute(UObject* marker)
{
    if (!marker) {
        return false;
    }
    sdk::call::Params route(sdk::reflect::FindFunction(sdk::ue::ClassOf(marker), names::kHasValidNavPath));
    return sdk::call::Invoke(marker, route) && route.GetBool(names::kReturnValue).value_or(false);
}

std::optional<Mover> CurrentMover()
{
    UObject* riding = sdk::call::CallGetter(session::PlayerController(), names::kGetMountedVehicle);
    UObject* actor = riding ? riding : session::Pawn();
    const auto at = CallVectorGetter(actor, names::kGetActorLocation);
    const auto rotation = CallRotatorGetter(actor, names::kGetActorRotation);
    if (!at || !rotation) {
        return std::nullopt;
    }
    return Mover{actor, riding != nullptr, *at, rotation->yaw};
}

// Where a move from here really starts. A trip still in the air started from the ground it left.
Spot StartOf(const Mover& mover)
{
    return teleport_land::InAirFrom().value_or(Spot{mover.at, mover.yaw});
}

// Lands on the highest ground under target below top, and remembers where the move started.
bool Travel(const char* what, const Mover& mover, const FVector& target, float top, float yaw, bool bringBike,
            std::optional<teleport_land::Band> band = std::nullopt)
{
    const Spot start = StartOf(mover);
    if (!teleport_land::Start({what, mover.actor, mover.riding, bringBike, target, yaw, top, start, band})) {
        return false;
    }
    back = start;
    return true;
}

// Moves that many metres along the way you face, turned by turn degrees, and lands on ground near your height. You
// keep facing the same way.
bool JumpAlong(const char* what, float turn, float metres, bool bringBike)
{
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    const float yaw = Radians(mover->yaw + turn);
    const float distance = metres * 100.0f;
    const FVector target{mover->at.x + std::cos(yaw) * distance, mover->at.y + std::sin(yaw) * distance, mover->at.z};
    // Ground near the player's height comes first. The trace from the top is only for when there is none.
    const teleport_land::Band band{distance * kJumpClimb, distance * kJumpDrop};
    return Travel(what, *mover, target, kTraceTop, mover->yaw, bringBike, band);
}

// Lands on the closest ground above or below the floor you stand on, no further than that many metres.
bool JumpVertical(float metres, bool up, bool bringBike)
{
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    const float floor = teleport_land::FloorUnder(mover->at, mover->riding);
    const float yaw = Radians(mover->yaw);
    for (const float ahead : {0.0f, kJumpAhead}) {
        const float x = mover->at.x + std::cos(yaw) * ahead;
        const float y = mover->at.y + std::sin(yaw) * ahead;
        if (const auto ground = teleport_land::NextGround(x, y, floor, metres * 100.0f, up)) {
            // The ground has room over it, so the trace from just above it lands right there.
            return Travel(up ? "jump up" : "jump down", *mover, *ground, ground->z + kGroundLift, mover->yaw,
                          bringBike);
        }
    }
    xt::log::Info("jump {}: no ground within {:.0f} m", up ? "up" : "down", metres);
    return false;
}

}

const char* MissingWaypoint()
{
    const bool found = HasFunction(names::kMap3D, names::kGetUserWaypointEndLocation) &&
                       sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMap3D), names::kUserWaypointMarker) &&
                       HasFunction(names::kMapWaypointMarker, names::kHasValidNavPath);
    if (!found) {
        return "Needs Map3D.GetUserWaypointEndLocation. Not found in this game build.";
    }
    return MissingLanding();
}

const char* MissingMission()
{
    const bool mapMarker =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMap3D), names::kMissionWaypointMarker) &&
        HasFunction(names::kMapWaypointMarker, names::kHasValidNavPath) &&
        HasFunction(names::kMapWaypointMarker, names::kGetEndLocation);
    if (const char* reason = objective::Missing(); reason && !mapMarker) {
        return reason;
    }
    return MissingLanding();
}

const char* MissingLanding()
{
    const bool canLand = HasFunction(names::kKismetSystemLibrary, names::kLineTraceSingle) &&
                         HasFunction(names::kActor, names::kGetRootComponent) &&
                         HasFunction(names::kPawn, names::kGetMovementComponent) &&
                         HasFunction(names::kPrimitiveComponent, names::kSetPhysicsLinearVelocity);
    return canLand ? nullptr : "Needs KismetSystemLibrary.LineTraceSingle_NEW. Not found in this game build.";
}

const char* MissingTeleport()
{
    const bool found = HasFunction(names::kActor, names::kTeleportTo) &&
                       HasFunction(names::kActor, names::kGetActorLocation) &&
                       HasFunction(names::kActor, names::kGetActorRotation) &&
                       HasFunction(names::kBendPlayerController, names::kGetBendPlayerPawn);
    return found ? nullptr : "Needs Actor.K2_TeleportTo. Not found in this game build.";
}

const char* MissingAim()
{
    const bool found = HasFunction(names::kBendPlayerController, names::kGetCamManager) &&
                       HasFunction(names::kPlayerCameraManager, names::kGetCameraLocation) &&
                       HasFunction(names::kPlayerCameraManager, names::kGetCameraRotation);
    return found ? nullptr : "Needs PlayerCameraManager.GetCameraLocation. Not found in this game build.";
}

bool GoToWaypoint(bool bringBike)
{
    UObject* map3d = Map();
    // Clearing the marker keeps its end location, so a cleared marker is told apart by its route.
    if (!HasRoute(sdk::reflect::ReadObject(map3d, names::kUserWaypointMarker))) {
        xt::log::Info("no waypoint set");
        return false;
    }
    const auto marker = CallVectorGetter(map3d, names::kGetUserWaypointEndLocation);
    // The map gives back the origin when no marker is set.
    if (!marker || (marker->x == 0.0f && marker->y == 0.0f && marker->z == 0.0f)) {
        xt::log::Info("no waypoint set");
        return false;
    }
    const auto mover = CurrentMover();
    // The marker's height is a fixed one above the map, not the ground. The trip waits there until the ground is found.
    return mover && Travel("waypoint", *mover, *marker, kTraceTop, mover->yaw, bringBike);
}

bool GoToObjective(const objective::Target& target, bool bringBike)
{
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    FVector at = target.at;
    const auto bikeAt = CallVectorGetter(mover->riding ? nullptr : session::Bike(), names::kGetActorLocation);
    const float dx = mover->at.x - at.x;
    const float dy = mover->at.y - at.y;
    const float away = std::sqrt(dx * dx + dy * dy);
    if (bikeAt && std::abs(bikeAt->x - at.x) < kOnBike && std::abs(bikeAt->y - at.y) < kOnBike && away > kBikeSide) {
        // A step such as "Return to your bike" rides on the bike. You land beside it on the side you came from, and the
        // bike stays put.
        at.x += dx / away * kBikeSide;
        at.y += dy / away * kBikeSide;
        bringBike = false;
    }
    return Travel("objective", *mover, at, at.z + kGroundLift, mover->yaw, bringBike, kMarkerBand);
}

bool GoToMissionMarker(bool bringBike)
{
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    if (const auto target = objective::Current(mover->at)) {
        return GoToObjective(*target, bringBike);
    }
    // The map's route marker, for one no objective actor carries. The map makes it the first time it opens.
    UObject* marker = sdk::reflect::ReadObject(Map(), names::kMissionWaypointMarker);
    if (!HasRoute(marker)) {
        xt::log::Info("no objective marker shown");
        return false;
    }
    const auto end = CallVectorGetter(marker, names::kGetEndLocation);
    if (!end) {
        return false;
    }
    // The end is a real spot on the route, not a fixed height like the map marker. Tracing from just above it keeps a
    // roof out of the way.
    return Travel("mission marker", *mover, *end, end->z + kGroundLift, mover->yaw, bringBike);
}

bool GoBack(bool bringBike)
{
    if (!back) {
        xt::log::Info("no spot to go back to yet");
        return false;
    }
    // Travel replaces back with where this move starts, so it is copied first.
    const Spot spot = *back;
    const auto mover = CurrentMover();
    // Someone stood at the spot, so its ground is just below it. Tracing from just above keeps a roof out of the way.
    return mover && Travel("back", *mover, spot.at, spot.at.z + kGroundLift, spot.yaw, bringBike);
}

bool JumpForward(float metres, bool bringBike)
{
    return JumpAlong("jump", 0.0f, metres, bringBike);
}

bool JumpBackward(float metres, bool bringBike)
{
    return JumpAlong("jump back", 180.0f, metres, bringBike);
}

bool JumpUp(float metres, bool bringBike)
{
    return JumpVertical(metres, true, bringBike);
}

bool JumpDown(float metres, bool bringBike)
{
    return JumpVertical(metres, false, bringBike);
}

bool GoToAimPoint(bool bringBike)
{
    UObject* camera = sdk::call::CallGetter(session::PlayerController(), names::kGetCamManager);
    const auto eye = CallVectorGetter(camera, names::kGetCameraLocation);
    const auto look = CallRotatorGetter(camera, names::kGetCameraRotation);
    if (!eye || !look) {
        xt::log::Warn("aim point: could not read the camera");
        return false;
    }
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    const float pitch = Radians(look->pitch);
    const float yaw = Radians(look->yaw);
    const FVector dir{std::cos(pitch) * std::cos(yaw), std::cos(pitch) * std::sin(yaw), std::sin(pitch)};
    const FVector end{eye->x + dir.x * kAimReach, eye->y + dir.y * kAimReach, eye->z + dir.z * kAimReach};
    const auto hit = teleport_land::Trace(*eye, end);
    if (!hit) {
        xt::log::Info("aim point: nothing within reach of the camera");
        return false;
    }
    const FVector spot{hit->x - dir.x * kAimBack, hit->y - dir.y * kAimBack, hit->z - dir.z * kAimBack};
    return Travel("aim point", *mover, spot, spot.z + kGroundLift, look->yaw, bringBike);
}

std::optional<Place> Here()
{
    UObject* pawn = session::Pawn();
    const auto location = CallVectorGetter(pawn, names::kGetActorLocation);
    const auto rotation = CallRotatorGetter(pawn, names::kGetActorRotation);
    if (!location || !rotation) {
        return std::nullopt;
    }
    return Place{location->x, location->y, location->z, rotation->yaw};
}

bool GoLand(const Place& place, bool bringBike, std::optional<teleport_land::Band> band)
{
    const auto mover = CurrentMover();
    const FVector target{place.x, place.y, place.z};
    return mover && Travel("place", *mover, target, place.z + kGroundLift, place.yaw, bringBike, band);
}

bool Go(const Place& place, bool bringBike)
{
    const auto mover = CurrentMover();
    if (!mover) {
        return false;
    }
    const Spot start = StartOf(*mover);
    const FVector target{place.x, place.y, place.z};
    const bool moved = TeleportActor(mover->actor, target, place.yaw);
    xt::log::Info("teleport {} to {:.0f} {:.0f} {:.0f}: {}", mover->riding ? "riding" : "on foot", place.x,
                    place.y, place.z, moved ? "ok" : "failed");
    if (!moved) {
        return false;
    }
    // A trip still in the air would pull the player back to its own target.
    teleport_land::Cancel();
    back = start;
    UObject* bike = session::Bike();
    if (!mover->riding && bringBike && bike && bike != session::Pawn()) {
        const float yaw = Radians(place.yaw);
        const FVector side{target.x - std::sin(yaw) * kBikeSide, target.y + std::cos(yaw) * kBikeSide, target.z};
        if (!TeleportActor(bike, side, place.yaw)) {
            xt::log::Warn("bike was left behind");
        }
    }
    return true;
}

}
