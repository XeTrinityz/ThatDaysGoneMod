#include "game/player_move.h"

#include "xt/core/log.h"
#include "game/player_scaled.h"
#include "game/session.h"
#include "game/teleport.h"
#include "game/teleport_land.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string_view>

namespace tdgm::game::player_move {
namespace {

namespace names = sdk::names;
using sdk::ue::FRotator;
using sdk::ue::FVector;
using sdk::ue::UObject;

// A frame longer than this is a hitch or a load. Flying the whole gap at once would throw the pawn far.
constexpr float kMaxFrameSeconds = 0.1f;
// When the pawn ends up this far from where noclip put it, something else moved it, such as a teleport.
constexpr float kMovedAway = 500.0f;
// The furthest a Move Speed push carries the pawn in one frame.
constexpr float kMaxPush = 150.0f;
// Below this the move input or the ground speed is too small to push along.
constexpr float kMinInput = 0.1f;
constexpr float kMinSpeed = 10.0f;
// How far under the pawn's origin its floor is looked for. Standing, the origin is about kGroundLift over it.
constexpr float kFloorReach = 300.0f;
constexpr float kOnGround = teleport_land::kGroundLift + 30.0f;
// The highest step a push climbs by itself, on top of the slope the step itself allows.
constexpr float kStepHeight = 45.0f;
// Ground further down than this is a ledge. The push stops there and the walk carries the pawn off it.
constexpr float kLedge = 60.0f;
// A push lands this far over the ground ahead, so the sweep does not catch on an uphill slope. The walk settles it.
constexpr float kLift = 2.0f;

// Game thread only. The pawn copies its MaxDesiredGroundSpeed into the movement's MaxWalkSpeed every frame it
// moves, and the controller sets it on each walk or sprint change. So a lower speed goes on the pawn's value.
player_scaled::ScaledFloat groundSpeed{names::kMaxDesiredGroundSpeed};
player_scaled::ScaledFloat crouchSpeed{names::kMaxWalkSpeedCrouched};

struct Flight {
    UObject* pawn;
    UObject* movement;
    bool collision;
    // Where noclip last put the pawn.
    FVector at;
};
std::optional<Flight> flight;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasMovementProperty(std::string_view property)
{
    return HasFunction(names::kPawn, names::kGetMovementComponent) &&
           sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kCharacterMovementComponent), property);
}

// The pawn's character movement, or null while there is none.
UObject* Movement(UObject* pawn)
{
    UObject* movement = sdk::call::CallGetter(pawn, names::kGetMovementComponent);
    return sdk::reflect::IsA(movement, sdk::reflect::FindClass(names::kCharacterMovementComponent)) ? movement
                                                                                                     : nullptr;
}

std::optional<FVector> CallVector(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

std::optional<FRotator> CallRotator(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetRotator(names::kReturnValue) : std::nullopt;
}

sdk::ue::UFunction* StaticsFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kGameplayStatics), function);
}

// A GameplayStatics call that takes only the world context.
std::optional<sdk::call::Params> CallStatics(std::string_view function, UObject* context)
{
    sdk::call::Params params(StaticsFunction(function));
    if (!params.SetUObject(names::kWorldContextObject, context) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kGameplayStatics)), params)) {
        return std::nullopt;
    }
    return params;
}

std::optional<std::uint8_t> ModeValue(std::string_view entry)
{
    const sdk::ue::UProperty* param = sdk::reflect::FindProperty(
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kCharacterMovementComponent),
                                   names::kSetMovementMode),
        names::kNewMovementMode);
    return param ? sdk::reflect::EnumValue(sdk::ue::EnumOf(param), entry) : std::nullopt;
}

// The game skips the change when the mode is already set, so this is cheap to call every frame.
bool SetMode(UObject* movement, std::string_view entry)
{
    const auto value = ModeValue(entry);
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(movement), names::kSetMovementMode));
    return value && params.SetByte(names::kNewMovementMode, *value) && sdk::call::Invoke(movement, params);
}

bool SetCollision(UObject* actor, bool on)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kSetActorEnableCollision));
    return params.SetBool(names::kNewActorEnableCollision, on) && sdk::call::Invoke(actor, params);
}

// A sweep stops the actor at the first thing in the way.
bool PlaceAt(UObject* actor, const FVector& at, bool sweep = false)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kSetActorLocation));
    return params.SetVector(names::kNewLocation, at) && params.SetBool(names::kSweep, sweep) &&
           params.SetBool(names::kTeleport, true) && sdk::call::Invoke(actor, params);
}

float Radians(float degrees)
{
    return degrees * std::numbers::pi_v<float> / 180.0f;
}

// The game's move input is flat and turned to the camera's yaw. Forward input follows the camera's pitch too, so
// looking up and pressing forward climbs.
FVector FlyDirection(const FVector& input, const FRotator& look)
{
    const float yaw = Radians(look.yaw);
    const float pitch = Radians(look.pitch);
    const FVector flatForward{std::cos(yaw), std::sin(yaw), 0.0f};
    const FVector right{-std::sin(yaw), std::cos(yaw), 0.0f};
    float forward = input.x * flatForward.x + input.y * flatForward.y;
    float side = input.x * right.x + input.y * right.y;
    // Diagonal input adds up to more than full stick.
    if (const float length = std::hypot(forward, side); length > 1.0f) {
        forward /= length;
        side /= length;
    }
    return {std::cos(pitch) * flatForward.x * forward + right.x * side,
            std::cos(pitch) * flatForward.y * forward + right.y * side, std::sin(pitch) * forward};
}

// Gives the pawn its collision back. land also puts it back in walking and on the ground under it.
void EndFlight(bool land)
{
    if (!flight) {
        return;
    }
    const Flight ended = *flight;
    flight.reset();
    if (!sdk::engine::IsLive(ended.pawn)) {
        return;
    }
    SetCollision(ended.pawn, ended.collision);
    if (!land || !sdk::engine::IsLive(ended.movement)) {
        xt::log::Info("noclip off without landing");
        return;
    }
    SetMode(ended.movement, names::kMoveWalking);
    const auto here = teleport::Here();
    const bool landed = here && teleport::GoLand(*here, false, teleport::kMarkerBand);
    xt::log::Info("noclip off, {}", landed ? "landing" : "no ground found, falling");
}

bool StartFlight(UObject* pawn)
{
    UObject* movement = Movement(pawn);
    const auto at = CallVector(pawn, names::kGetActorLocation);
    const auto collision = sdk::reflect::ReadBool(pawn, names::kActorEnableCollision);
    if (!movement || !at || !collision || !SetCollision(pawn, false)) {
        return false;
    }
    flight = Flight{pawn, movement, *collision, *at};
    xt::log::Info("noclip on at {:.0f} {:.0f} {:.0f}, collision was {}", at->x, at->y, at->z,
                    *collision ? "on" : "off");
    return true;
}

std::optional<float> GroundSpeed(UObject* movement)
{
    const std::array pathX{names::kVelocity, names::kVectorX};
    const std::array pathY{names::kVelocity, names::kVectorY};
    const auto x = sdk::reflect::ReadFloat(movement, pathX);
    const auto y = sdk::reflect::ReadFloat(movement, pathY);
    return x && y ? std::optional{std::hypot(*x, *y)} : std::nullopt;
}

bool MovingOnGround(UObject* movement)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(movement), names::kIsMovingOnGround));
    return sdk::call::Invoke(movement, params) && params.GetBool(names::kReturnValue).value_or(false);
}

// Walking and running are root motion, which sets the velocity itself, so a higher top speed never shows. The pawn
// is moved on directly instead, (scale - 1) times its own ground speed along the move input. It keeps its height
// over the ground ahead, so it follows slopes and steps, and a sweep stops it at walls.
void Push(UObject* pawn, UObject* movement, float scale)
{
    if (!movement || flight || Paused(pawn) || !MovingOnGround(movement) ||
        sdk::call::CallGetter(session::PlayerController(), names::kGetMountedVehicle)) {
        return;
    }
    const auto delta = CallStatics(names::kGetWorldDeltaSeconds, pawn);
    const auto seconds = delta ? delta->GetFloat(names::kReturnValue) : std::nullopt;
    const auto input = CallVector(pawn, names::kGetLastMovementInputVector);
    const auto here = CallVector(pawn, names::kGetActorLocation);
    const auto speed = GroundSpeed(movement);
    if (!seconds || !input || !here || !speed) {
        return;
    }
    const float inputLength = std::hypot(input->x, input->y);
    if (inputLength < kMinInput || *speed < kMinSpeed) {
        return;
    }
    const auto floor = teleport_land::Trace(*here, FVector{here->x, here->y, here->z - kFloorReach});
    if (!floor || here->z - floor->z > kOnGround) {
        return;
    }
    const float step =
        std::min((scale - 1.0f) * *speed * std::clamp(*seconds, 0.0f, kMaxFrameSeconds), kMaxPush);
    const float x = here->x + input->x / inputLength * step;
    const float y = here->y + input->y / inputLength * step;
    // Ground may rise or fall about as much as the step is long, so the push follows a slope but not a cliff.
    const float top = floor->z + kStepHeight + step;
    const auto ground = teleport_land::Trace(FVector{x, y, top}, FVector{x, y, floor->z - kLedge - step});
    // A trace that starts inside a rock or a wall hits right where it starts. That is no ground to stand on.
    if (!ground || ground->z >= top - 1.0f) {
        return;
    }
    PlaceAt(pawn, FVector{x, y, ground->z + (here->z - floor->z) + kLift}, true);
}

}

bool Paused(UObject* context)
{
    const auto paused = CallStatics(names::kIsGamePaused, context);
    return !paused || paused->GetBool(names::kReturnValue).value_or(true);
}

const char* MissingMoveSpeed()
{
    if (const char* reason = teleport::MissingLanding()) {
        return reason;
    }
    const bool found =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPawn), names::kMaxDesiredGroundSpeed) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMovementComponent), names::kVelocity) &&
        HasFunction(names::kCharacterMovementComponent, names::kIsMovingOnGround) &&
        HasFunction(names::kPawn, names::kGetLastMovementInputVector) &&
        HasFunction(names::kActor, names::kSetActorLocation) &&
        HasFunction(names::kGameplayStatics, names::kGetWorldDeltaSeconds) &&
        HasFunction(names::kGameplayStatics, names::kIsGamePaused) &&
        HasMovementProperty(names::kMaxWalkSpeedCrouched);
    return found ? nullptr : "Needs BendPawn.MaxDesiredGroundSpeed. Not found in this game build.";
}

const char* MissingNoclip()
{
    if (const char* reason = teleport::MissingLanding()) {
        return reason;
    }
    if (const char* reason = teleport::MissingAim()) {
        return reason;
    }
    const bool found =
        HasFunction(names::kPawn, names::kGetMovementComponent) &&
        HasFunction(names::kPawn, names::kGetLastMovementInputVector) &&
        HasFunction(names::kCharacterMovementComponent, names::kSetMovementMode) &&
        HasFunction(names::kActor, names::kSetActorEnableCollision) &&
        HasFunction(names::kActor, names::kSetActorLocation) &&
        HasFunction(names::kGameplayStatics, names::kGetWorldDeltaSeconds) &&
        HasFunction(names::kGameplayStatics, names::kIsGamePaused) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kActor), names::kActorEnableCollision) &&
        ModeValue(names::kMoveNone) && ModeValue(names::kMoveWalking);
    return found ? nullptr : "Needs CharacterMovementComponent.SetMovementMode. Not found in this game build.";
}

bool SetMoveSpeed(float scale)
{
    UObject* pawn = session::Pawn();
    UObject* movement = Movement(pawn);
    const float slower = std::min(scale, 1.0f);
    // Crouching uses the lower of the two speeds, so both scale.
    const bool walk = groundSpeed.Apply(pawn, slower);
    const bool crouch = crouchSpeed.Apply(movement, slower);
    if (scale > 1.0f) {
        Push(pawn, movement, scale);
    }
    return walk && crouch;
}

bool SetNoclip(bool on, float metresPerSecond)
{
    if (!on) {
        EndFlight(true);
        return true;
    }
    UObject* pawn = session::Pawn();
    if (!pawn) {
        return false;
    }
    if (flight && flight->pawn != pawn) {
        EndFlight(false);
    }
    // Mounting the bike hands the pawn to the ride, so noclip lets go of it without landing.
    if (sdk::call::CallGetter(session::PlayerController(), names::kGetMountedVehicle)) {
        EndFlight(false);
        return true;
    }
    if (!flight && !StartFlight(pawn)) {
        return false;
    }
    if (!SetMode(flight->movement, names::kMoveNone)) {
        return false;
    }
    const auto paused = CallStatics(names::kIsGamePaused, pawn);
    if (!paused || paused->GetBool(names::kReturnValue).value_or(true)) {
        return true;
    }
    const auto delta = CallStatics(names::kGetWorldDeltaSeconds, pawn);
    const auto now = CallVector(pawn, names::kGetActorLocation);
    const auto input = CallVector(pawn, names::kGetLastMovementInputVector);
    UObject* camera = sdk::call::CallGetter(session::PlayerController(), names::kGetCamManager);
    const auto look = CallRotator(camera, names::kGetCameraRotation);
    const auto seconds = delta ? delta->GetFloat(names::kReturnValue) : std::nullopt;
    if (!now || !input || !look || !seconds) {
        return true;
    }
    if (std::hypot(now->x - flight->at.x, now->y - flight->at.y, now->z - flight->at.z) > kMovedAway) {
        flight->at = *now;
    }
    const FVector direction = FlyDirection(*input, *look);
    const float step = metresPerSecond * 100.0f * std::clamp(*seconds, 0.0f, kMaxFrameSeconds);
    flight->at = {flight->at.x + direction.x * step, flight->at.y + direction.y * step,
                  flight->at.z + direction.z * step};
    // Placed every frame, even standing still, so nothing the game does on its own makes the pawn drift.
    PlaceAt(pawn, flight->at);
    return true;
}

}
