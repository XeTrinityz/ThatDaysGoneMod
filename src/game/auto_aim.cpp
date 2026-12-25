#include "game/auto_aim.h"

#include "xt/core/guard.h"
#include "game/items_kit.h"
#include "game/player_move.h"
#include "game/session.h"
#include "game/teleport_land.h"
#include "game/threats_kill.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::auto_aim {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using items_kit::HasFunction;
using items_kit::HasProperty;
using sdk::ue::FName;
using sdk::ue::FRotator;
using sdk::ue::FVector;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

constexpr float kReachMetres = 120.0f;
constexpr float kDegrees = 180.0f / std::numbers::pi_v<float>;
// How far from the head a trace may stop and still count as reaching it.
constexpr float kHeadRoom = 60.0f;
// Horde members are drawn without an actor, so their height is taken from the ground.
constexpr float kCrowdHead = 145.0f;
constexpr float kCrowdDrop = 200.0f;
// A horde member has no identity here. The one nearest to where it last was is taken for the same one.
constexpr float kCrowdStep = 120.0f;
// It's renewed every frame and runs out by itself soon after the last one.
constexpr float kLookSeconds = 0.05f;
constexpr auto kSearchRest = std::chrono::milliseconds(80);
// An enemy that runs behind a post isn't let go at once.
constexpr auto kHiddenGrace = std::chrono::milliseconds(400);

struct Target {
    // Null for a horde member.
    UObject* pawn = nullptr;
    FVector stands{};
    FVector head{};
    Clock::time_point seen;
};

// Game thread only.
std::optional<Target> target;
Clock::time_point searchAgain;

float Distance(const FVector& a, const FVector& b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

bool Says(UObject* object, std::string_view getter)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), getter));
    return sdk::call::Invoke(object, params) && params.GetBool(names::kReturnValue).value_or(false);
}

std::optional<FVector> VectorOf(UObject* object, std::string_view getter)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), getter));
    return sdk::call::Invoke(object, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

bool HasBone(const UObject* mesh, FName bone)
{
    const auto* bones = sdk::ue::Read<const std::byte*>(mesh, offsets::kMeshBones);
    const auto count = bones ? sdk::ue::Read<std::int32_t>(mesh, offsets::kMeshBones + offsets::kScriptArrayNum) : 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const auto name = sdk::ue::Read<FName>(bones, static_cast<std::size_t>(i) * offsets::kMeshBoneSize);
        if (name.index == bone.index && name.number == bone.number) {
            return true;
        }
    }
    return false;
}

// The middle of the body when it has no bone by that name.
std::optional<FVector> HeadOf(UObject* pawn)
{
    static const auto head = sdk::engine::FindName(names::kHead);
    UObject* body = sdk::reflect::ReadObject(pawn, names::kMesh);
    const UObject* mesh = sdk::engine::IsLive(body) ? sdk::reflect::ReadObject(body, names::kSkeletalMesh) : nullptr;
    if (head && sdk::engine::IsLive(mesh) && HasBone(mesh, *head)) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(body), names::kGetSocketLocation));
        if (params.SetName(names::kInSocketName, *head) && sdk::call::Invoke(body, params)) {
            return params.GetVector(names::kReturnValue);
        }
    }
    return VectorOf(pawn, names::kGetActorLocation);
}

bool InSight(const FVector& eye, const FVector& head)
{
    const auto hit = teleport_land::Trace(eye, head);
    return !hit || Distance(*hit, head) < kHeadRoom;
}

bool Alive(const UObject* pawn)
{
    return sdk::engine::IsLive(pawn) && sdk::reflect::ReadFloat(pawn, names::kHealth).value_or(0.0f) > 0.0f;
}

FRotator Toward(const FVector& eye, const FVector& at)
{
    const float x = at.x - eye.x, y = at.y - eye.y, z = at.z - eye.z;
    return {std::atan2(z, std::hypot(x, y)) * kDegrees, std::atan2(y, x) * kDegrees, 0.0f};
}

// The aiming camera owns the angle and writes over the controller's, so the camera is what gets turned. Its look at
// eases in over many frames unless it's told to update at once.
void Look(UObject* manager, const FVector& at)
{
    UObject* camera = sdk::call::CallGetter(manager, names::kGetActiveCam);
    if (!camera) {
        return;
    }
    sdk::call::Params look(sdk::reflect::FindFunction(sdk::ue::ClassOf(camera), names::kLookAt));
    if (look.SetVector(names::kLookAtPoint, at) && look.SetFloat(names::kLookAtTime, kLookSeconds) &&
        look.SetBool(names::kInterruptable, false) && sdk::call::Invoke(camera, look)) {
        sdk::call::Params now(sdk::reflect::FindFunction(sdk::ue::ClassOf(camera), names::kInstantUpdate));
        sdk::call::Invoke(camera, now);
    }
}

// Degrees between where the camera looks and the spot.
float Off(const FVector& eye, const FRotator& look, const FVector& at)
{
    const FRotator to = Toward(eye, at);
    const float a = look.pitch / kDegrees, b = to.pitch / kDegrees, turn = (to.yaw - look.yaw) / kDegrees;
    const float same = std::sin(a) * std::sin(b) + std::cos(a) * std::cos(b) * std::cos(turn);
    return std::acos(std::clamp(same, -1.0f, 1.0f)) * kDegrees;
}

std::optional<FVector> CrowdHead(const FVector& stands)
{
    const auto ground = teleport_land::Trace({stands.x, stands.y, stands.z + 50.0f},
                                             {stands.x, stands.y, stands.z - kCrowdDrop});
    return ground ? std::optional(FVector{stands.x, stands.y, ground->z + kCrowdHead}) : std::nullopt;
}

std::optional<Target> Pick(const FVector& eye, const FRotator& look, float degrees)
{
    struct Choice {
        float off;
        Target target;
    };
    std::vector<Choice> choices;
    for (UObject* pawn : threats_kill::NearbyEnemies(kReachMetres)) {
        const auto head = pawn != session::Pawn() && Alive(pawn) ? HeadOf(pawn) : std::nullopt;
        if (!head) {
            continue;
        }
        if (const float off = Off(eye, look, *head); off <= degrees) {
            choices.push_back({off, {pawn, *head, *head, {}}});
        }
    }
    if (!threats_kill::MissingCrowd()) {
        for (const FVector& stands : threats_kill::CrowdPositions()) {
            if (Distance(eye, stands) > kReachMetres * 100.0f) {
                continue;
            }
            if (const float off = Off(eye, look, stands); off <= degrees) {
                choices.push_back({off, {nullptr, stands, stands, {}}});
            }
        }
    }
    std::ranges::sort(choices, {}, &Choice::off);
    // Each one takes a trace or two, and in a horde the first few are enough.
    constexpr std::size_t kTries = 12;
    for (std::size_t i = 0; i < std::min(choices.size(), kTries); ++i) {
        Target found = choices[i].target;
        if (!found.pawn) {
            const auto head = CrowdHead(found.stands);
            if (!head) {
                continue;
            }
            found.head = *head;
        }
        if (InSight(eye, found.head)) {
            found.seen = Clock::now();
            return found;
        }
    }
    return std::nullopt;
}

// False once the enemy is dead or gone.
bool Follow(Target& at)
{
    if (at.pawn) {
        const auto head = Alive(at.pawn) ? HeadOf(at.pawn) : std::nullopt;
        if (!head) {
            return false;
        }
        at.head = *head;
    } else {
        const auto crowd = threats_kill::CrowdPositions();
        const auto near = std::ranges::min_element(crowd, {}, [&at](const FVector& stands) {
            return Distance(stands, at.stands);
        });
        const auto head = near != crowd.end() && Distance(*near, at.stands) < kCrowdStep ? CrowdHead(*near)
                                                                                      : std::nullopt;
        if (!head) {
            return false;
        }
        at.stands = *near;
        at.head = *head;
    }
    return true;
}

bool StillSeen(Target& at, const FVector& eye)
{
    const auto now = Clock::now();
    if (InSight(eye, at.head)) {
        at.seen = now;
    }
    return now - at.seen < kHiddenGrace;
}

}

const char* Missing()
{
    const bool found = HasFunction(names::kKismetSystemLibrary, names::kLineTraceSingle) &&
                       HasFunction(names::kBendCamManager, names::kGetActiveCam) &&
                       HasFunction(names::kBendCamFollow, names::kLookAt) &&
                       HasFunction(names::kBendCamFollow, names::kInstantUpdate) &&
                       HasFunction(names::kBendPawn, names::kIsAimingGun) &&
                       HasFunction(names::kBendPlayerController, names::kGetMountedVehicle) &&
                       HasFunction(names::kBendPlayerController, names::kGetCamManager) &&
                       HasFunction(names::kPlayerCameraManager, names::kGetCameraLocation) &&
                       HasFunction(names::kPlayerCameraManager, names::kGetCameraRotation) &&
                       HasFunction(names::kSceneComponent, names::kGetSocketLocation) &&
                       HasProperty(names::kBendPawn, names::kHealth);
    return found ? nullptr : "Needs BendPawn.IsAimingGun. Not found in this game build.";
}

void Update(float degrees)
{
    UObject* pawn = session::Pawn();
    UObject* controller = session::PlayerController();
    if (!pawn || !controller || !Says(pawn, names::kIsAimingGun) ||
        sdk::call::CallGetter(controller, names::kGetMountedVehicle) || player_move::Paused(pawn)) {
        return Stop();
    }
    UObject* camera = sdk::call::CallGetter(controller, names::kGetCamManager);
    const auto eye = camera ? VectorOf(camera, names::kGetCameraLocation) : std::nullopt;
    if (!eye) {
        return Stop();
    }
    if (target && !(Follow(*target) && StillSeen(*target, *eye))) {
        target.reset();
    }
    if (!target) {
        const auto now = Clock::now();
        if (now < searchAgain) {
            return;
        }
        searchAgain = now + kSearchRest;
        sdk::call::Params looks(sdk::reflect::FindFunction(sdk::ue::ClassOf(camera), names::kGetCameraRotation));
        const auto look = sdk::call::Invoke(camera, looks) ? looks.GetRotator(names::kReturnValue) : std::nullopt;
        target = look ? Pick(*eye, *look, degrees) : std::nullopt;
    }
}

void Frame()
{
    if (!target) {
        return;
    }
    const bool ran = xt::guard::Run("auto aim", [] {
        UObject* controller = session::PlayerController();
        UObject* camera = controller ? sdk::call::CallGetter(controller, names::kGetCamManager) : nullptr;
        if (camera && Follow(*target)) {
            Look(camera, target->head);
        } else {
            target.reset();
        }
    });
    if (!ran) {
        target.reset();
    }
}

void Stop()
{
    target.reset();
    searchAgain = {};
}

}
