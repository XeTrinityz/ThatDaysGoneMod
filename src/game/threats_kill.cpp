#include "game/threats_kill.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/threats.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::threats_kill {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using sdk::ue::FVector;
using sdk::ue::UObject;

// A crowd handle keeps its index in 15 bits, and all ones means no member.
constexpr std::uintptr_t kMaxCrowdHandles = 0x7FFF;

// Game thread only.
UObject* aiManager = nullptr;

sdk::ue::UFunction* PawnFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPawn), function);
}

sdk::ue::UFunction* EnemiesFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendAIManager), names::kGetEnemiesWithinRadius);
}

sdk::ue::UFunction* CrowdFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendCrowdFunctionLibrary), function);
}

// The ReturnValue list of pawns, when it is an array of object pointers as checked in this build.
const sdk::ue::UProperty* EnemiesParam()
{
    const sdk::ue::UProperty* list = sdk::reflect::FindProperty(EnemiesFunction(), names::kReturnValue);
    return threats::IsPropertyOf(list, names::kArrayProperty) &&
                   threats::IsPropertyOf(sdk::ue::InnerOf(list), names::kObjectProperty)
               ? list
               : nullptr;
}

std::vector<UObject*> Enemies(UObject* ai, float radius)
{
    // TArray layout: data pointer, then Num and Max.
    struct ObjectArray {
        UObject* const* data;
        std::int32_t num;
        std::int32_t max;
    };
    static_assert(sizeof(ObjectArray) == 16);
    const sdk::ue::UProperty* list = EnemiesParam();
    sdk::call::Params params(EnemiesFunction());
    if (!list || sdk::ue::ElementSizeOf(list) != static_cast<std::int32_t>(sizeof(ObjectArray))) {
        return {};
    }
    const std::int32_t offset = sdk::ue::OffsetOf(list);
    const auto parmsSize = static_cast<std::size_t>(sdk::ue::ParmsSizeOf(params.Function()));
    if (offset < 0 || static_cast<std::size_t>(offset) + sizeof(ObjectArray) > parmsSize ||
        !params.SetFloat(names::kDist, radius) || !sdk::call::Invoke(ai, params)) {
        return {};
    }
    ObjectArray array{};
    std::memcpy(&array, static_cast<const std::byte*>(params.Data()) + offset, sizeof(array));
    std::vector<UObject*> pawns;
    if (array.data && array.num > 0 && array.num <= array.max) {
        pawns.assign(array.data, array.data + array.num);
    }
    // The game frees the array it finds in the parameter before it fills it again. A call that finds nothing hands
    // this one back, so it is not leaked.
    if (array.data && params.SetFloat(names::kDist, 0.0f)) {
        sdk::call::Invoke(ai, params);
    }
    return pawns;
}

// The Handle parameter, when it is the two byte crowd handle as checked in this build.
const sdk::ue::UProperty* HandleParam(sdk::ue::UFunction* function)
{
    const sdk::ue::UProperty* handle = sdk::reflect::FindProperty(function, names::kHandle);
    if (!threats::IsPropertyOf(handle, names::kStructProperty) ||
        sdk::ue::ElementSizeOf(handle) != static_cast<std::int32_t>(sizeof(std::int16_t)) ||
        !sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::StructOf(handle)), names::kBendCrowdMemberHandle)) {
        return nullptr;
    }
    const std::int32_t offset = sdk::ue::OffsetOf(handle);
    return offset >= 0 && static_cast<std::size_t>(offset) + sizeof(std::int16_t) <= sdk::ue::ParmsSizeOf(function)
               ? handle
               : nullptr;
}

// Writes a plain index. The top bit marks a handle the game tracks, which the call does not need.
bool SetHandle(sdk::call::Params& params, std::int32_t index)
{
    const sdk::ue::UProperty* handle = HandleParam(params.Function());
    if (!handle) {
        return false;
    }
    const auto value = static_cast<std::int16_t>(index);
    std::memcpy(static_cast<std::byte*>(params.Data()) + sdk::ue::OffsetOf(handle), &value, sizeof(value));
    return true;
}

// The crowd member records, read where the game keeps them. count is how many handles are safe to pass.
struct Crowd {
    const std::byte* members = nullptr;
    const std::byte* poses = nullptr;
    std::int32_t count = 0;
};

// Empty before the crowd exists. Read again after every kill, since the game may move its lists.
std::optional<Crowd> ReadCrowd()
{
    const auto* global =
        reinterpret_cast<const std::byte* const*>(sdk::engine::Resolve(offsets::kCrowdManager).address);
    const std::byte* manager = global ? *global : nullptr;
    if (!manager) {
        return std::nullopt;
    }
    const std::byte* sim = manager + offsets::kCrowdSim;
    const auto begin = sdk::ue::Read<std::uintptr_t>(sim, offsets::kCrowdMembersBegin);
    const auto end = sdk::ue::Read<std::uintptr_t>(sim, offsets::kCrowdMembersEnd);
    const auto* poses = sdk::ue::Read<const std::byte*>(manager, offsets::kCrowdPoses);
    if (!begin || end < begin || !poses) {
        return std::nullopt;
    }
    const auto poseBegin = sdk::ue::Read<std::uintptr_t>(poses, offsets::kCrowdPosesBegin);
    const auto poseEnd = sdk::ue::Read<std::uintptr_t>(poses, offsets::kCrowdPosesEnd);
    if (poseEnd < poseBegin) {
        return std::nullopt;
    }
    // The game does not check a handle against either list, so only indices both lists hold are used.
    const std::uintptr_t members = (end - begin) / offsets::kCrowdMemberSize;
    const std::uintptr_t posed = (poseEnd - poseBegin) / offsets::kCrowdPoseSize;
    return Crowd{reinterpret_cast<const std::byte*>(begin), reinterpret_cast<const std::byte*>(poseBegin),
                 static_cast<std::int32_t>(std::min({members, posed, kMaxCrowdHandles}))};
}

// The game's own kill runs only while this bit is clear, and sets it.
bool IsDead(const Crowd& crowd, std::int32_t index)
{
    const std::size_t at = static_cast<std::size_t>(index) * offsets::kCrowdMemberSize + offsets::kCrowdMemberFlags;
    return (sdk::ue::Read<std::uint8_t>(crowd.members, at) & offsets::kCrowdMemberDead) != 0;
}

float DistanceSquared(const FVector& a, const FVector& b)
{
    const float x = a.x - b.x;
    const float y = a.y - b.y;
    const float z = a.z - b.z;
    return x * x + y * y + z * z;
}

// Kills every crowd member within the radius through KillCrowdMember, so the game handles it as its own kill.
int KillCrowd(const FVector& center, float radius)
{
    UObject* library = sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kBendCrowdFunctionLibrary));
    sdk::call::Params where(CrowdFunction(names::kGetCrowdMemberLocation));
    sdk::call::Params kill(CrowdFunction(names::kKillCrowdMember));
    if (!library) {
        return 0;
    }
    int killed = 0;
    for (std::int32_t index = 0;; ++index) {
        auto crowd = ReadCrowd();
        if (!crowd || index >= crowd->count) {
            break;
        }
        if (IsDead(*crowd, index) || !SetHandle(where, index) || !sdk::call::Invoke(library, where)) {
            continue;
        }
        const auto at = where.GetVector(names::kReturnValue);
        if (!at || DistanceSquared(*at, center) > radius * radius || !SetHandle(kill, index) ||
            !sdk::call::Invoke(library, kill)) {
            continue;
        }
        crowd = ReadCrowd();
        if (crowd && index < crowd->count && IsDead(*crowd, index)) {
            ++killed;
        }
    }
    return killed;
}

std::optional<FVector> Location(UObject* actor)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kGetActorLocation));
    return sdk::call::Invoke(actor, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

}

const char* MissingKillNearby()
{
    if (!EnemiesParam()) {
        return "Needs BendAIManager.GetEnemiesWithinRadius. Not found in this game build.";
    }
    if (!PawnFunction(names::kForceKill)) {
        return "Needs BendPawn.ForceKill. Not found in this game build.";
    }
    if (!HandleParam(CrowdFunction(names::kKillCrowdMember)) ||
        !HandleParam(CrowdFunction(names::kGetCrowdMemberLocation))) {
        return "Needs BendCrowdFunctionLibrary.KillCrowdMember and GetCrowdMemberLocation. Not found in this game "
               "build.";
    }
    return MissingCrowd();
}

const char* MissingCrowd()
{
    return sdk::engine::Resolve(offsets::kCrowdManager).address ? nullptr
                                                                : "Needs the crowd manager. Not found in this game build.";
}

std::vector<FVector> CrowdPositions()
{
    std::vector<FVector> positions;
    const auto crowd = ReadCrowd();
    for (std::int32_t index = 0; crowd && index < crowd->count; ++index) {
        if (!IsDead(*crowd, index)) {
            positions.push_back(sdk::ue::Read<FVector>(
                crowd->poses, static_cast<std::size_t>(index) * offsets::kCrowdPoseSize + offsets::kCrowdPoseLocation));
        }
    }
    return positions;
}

std::vector<UObject*> NearbyEnemies(float metres)
{
    UObject* ai = threats::Live(aiManager, names::kBendAIManager);
    // The game measures in centimetres.
    return ai ? Enemies(ai, metres * 100.0f) : std::vector<UObject*>{};
}

std::optional<int> KillNearby(float metres)
{
    UObject* player = session::Pawn();
    UObject* ai = threats::Live(aiManager, names::kBendAIManager);
    const auto center = player ? Location(player) : std::nullopt;
    if (!player || !ai || !center) {
        return std::nullopt;
    }
    // The game measures in centimetres.
    const float radius = metres * 100.0f;
    // Crowd first. A horde member that became a pawn can die with its crowd record, and is then skipped below.
    const int crowdKilled = KillCrowd(*center, radius);
    int killed = 0;
    for (UObject* pawn : Enemies(ai, radius)) {
        // A dead pawn can stay on the list for a while, and a kill on it does nothing.
        if (pawn == player || !sdk::engine::IsLive(pawn) ||
            sdk::reflect::ReadFloat(pawn, names::kHealth).value_or(0.0f) <= 0.0f) {
            continue;
        }
        // The player is passed as the killer, as in a normal kill.
        sdk::call::Params params(PawnFunction(names::kForceKill));
        if (params.SetUObject(names::kKiller, player) && params.SetBool(names::kForceRagdoll, true) &&
            sdk::call::Invoke(pawn, params)) {
            ++killed;
        }
    }
    xt::log::Info("killed {} enemies and {} crowd members within {} m", killed, crowdKilled, metres);
    return killed + crowdKilled;
}

}
