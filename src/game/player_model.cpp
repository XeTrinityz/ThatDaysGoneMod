#include "game/player_model.h"

#include "game/items_kit.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/looks.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"
#include "xt/core/hooks.h"
#include "xt/core/log.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace tdgm::game::player_model {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using items_kit::HasFunction;
using items_kit::HasProperty;
using sdk::ue::FName;
using sdk::ue::FVector;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

// In seconds of game time, later than any session gets.
constexpr float kAlwaysDrawn = 1e9f;
// A swap loads files and builds every part again, so a game that keeps changing the look back isn't fought each tick.
constexpr auto kRetry = std::chrono::seconds(2);
// The stumps and gore a freaker keeps hidden until it's hurt. Nothing would hide them on Deacon.
constexpr std::string_view kGoreFolder = "/dismember/";

struct State {
    UObject* pawn = nullptr;
    // Only compared with what the mesh wears now, never read.
    const UObject* applied = nullptr;
    std::string path;
    // The game's own look, by path, since nothing keeps it loaded once it's off.
    std::string original;
    // What Deacon's animations are made for.
    UObject* skeleton = nullptr;
    // Deacon's own body moves under this look and stays unseen. The byte is what the game had in its update flag.
    bool unseen = false;
    std::uint8_t update = 0;
    // The look didn't ask for its parts' bones before it was worn.
    bool asked = false;
    // How big the body is next to Deacon's, and the scale the game had on him.
    float size = 1.0f;
    FVector scale{1.0f, 1.0f, 1.0f};
    // A look that couldn't go on, so it isn't tried again every tick.
    std::string refused;
    Clock::time_point again;
};

// Game thread only.
State state;

// The parts of a smaller or bigger body, for the skin hook. The game may ask from other threads.
struct Sized {
    std::vector<const UObject*> parts;
    const UObject* body = nullptr;
    float size = 1.0f;
};
std::mutex sizedLock;
Sized sized;

void SetSized(Sized next)
{
    std::scoped_lock guard(sizedLock);
    sized = std::move(next);
}

UObject* Live(UObject* object)
{
    return sdk::engine::IsLive(object) ? object : nullptr;
}

UObject* MeshOf(UObject* pawn)
{
    return pawn ? Live(sdk::reflect::ReadObject(pawn, names::kMesh)) : nullptr;
}

// Forgets a Deacon who's gone.
UObject* CurrentMesh()
{
    UObject* pawn = Live(session::Pawn());
    if (pawn != state.pawn) {
        SetSized({});
        state = {};
        state.pawn = pawn;
    }
    return MeshOf(pawn);
}

// "/Game/Folder/name.name", without the class name FullName puts first.
std::string PathOf(const UObject* object)
{
    const std::string full = sdk::engine::FullName(object);
    const auto space = full.find(' ');
    return space == std::string::npos ? std::string() : full.substr(space + 1);
}

std::string AssetPath(std::string_view path)
{
    std::string full(sdk::looks::kRoot);
    full += path;
    full += '.';
    full += path.substr(path.rfind('/') + 1);
    return full;
}

UObject* LoadLook(const std::string& path)
{
    using LoadFn = UObject* (*)(sdk::ue::UClass* type, UObject* outer, const wchar_t* name, const wchar_t* file,
                                std::uint32_t flags, void* sandbox, bool reconcile);
    const auto load = reinterpret_cast<LoadFn>(sdk::engine::Resolve(offsets::kStaticLoadObject).address);
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendSkeletalMeshLookBase);
    if (!load || !type || path.empty()) {
        return nullptr;
    }
    const std::wstring wide(path.begin(), path.end());
    UObject* look = load(type, nullptr, wide.c_str(), nullptr, 0, nullptr, true);
    return look && sdk::reflect::IsA(look, type) ? look : nullptr;
}

UObject* BodyOf(const UObject* look)
{
    const auto* parts = sdk::ue::Read<const std::byte*>(look, offsets::kLookParts);
    const auto count = sdk::ue::Read<std::int32_t>(look, offsets::kLookParts + offsets::kScriptArrayNum);
    const auto main = sdk::ue::Read<std::int32_t>(look, offsets::kLookMainPart);
    if (!parts || main < 0 || main >= count) {
        return nullptr;
    }
    return Live(sdk::ue::Read<UObject*>(
        parts, static_cast<std::size_t>(main) * offsets::kLookPartSize + offsets::kLookPartMesh));
}

UObject* SkeletonOf(UObject* mesh)
{
    return mesh ? Live(sdk::reflect::ReadObject(mesh, names::kSkeleton)) : nullptr;
}

bool Lists(const UObject* skeleton, const UObject* other)
{
    const auto list = sdk::reflect::ReadArray(skeleton, names::kRuntimeCompatibleSkeletons);
    for (std::int32_t i = 0; list && i < list->count; ++i) {
        if (list->ObjectAt(i) == other) {
            return true;
        }
    }
    return false;
}

// The engine's own test before it starts a mesh's animations (0x27F2BE0). A mesh that fails it stands frozen.
bool Fits(const UObject* a, const UObject* b)
{
    return a && b && (a == b || Lists(a, b) || Lists(b, a));
}

// The two calls the game makes for a Horde Assault character.
bool Dress(UObject* mesh, UObject* look)
{
    sdk::call::Params dress(sdk::reflect::FindFunction(sdk::ue::ClassOf(mesh), names::kSetLook));
    if (!dress.SetUObject(names::kNewLook, look) || !dress.SetBool(names::kNeedsToWorkWithRagdoll, true) ||
        !sdk::call::Invoke(mesh, dress) || sdk::reflect::ReadObject(mesh, names::kLook) != look) {
        return false;
    }
    UObject* body = Live(sdk::reflect::ReadObject(mesh, names::kSkeletalMesh));
    UObject* physics = body ? Live(sdk::reflect::ReadObject(body, names::kPhysicsAsset)) : nullptr;
    sdk::call::Params fall(sdk::reflect::FindFunction(sdk::ue::ClassOf(mesh), names::kSetPhysicsAsset));
    if (physics && fall.SetUObject(names::kNewPhysicsAsset, physics) && fall.SetBool(names::kForceReInit, true)) {
        sdk::call::Invoke(mesh, fall);
    }
    return true;
}

struct Array {
    const std::byte* data;
    std::int32_t count;
};

Array ArrayAt(const UObject* object, std::size_t offset)
{
    const auto* data = sdk::ue::Read<const std::byte*>(object, offset);
    return {data, data ? sdk::ue::Read<std::int32_t>(object, offset + offsets::kScriptArrayNum) : 0};
}

template <class T>
void Write(void* base, std::size_t offset, const T& value)
{
    std::memcpy(static_cast<std::byte*>(base) + offset, &value, sizeof(T));
}

// Unreal's layout. A point goes through as a row on the left, and the fourth row moves it.
using Matrix = std::array<std::array<float, 4>, 4>;

FVector Through(const FVector& p, const Matrix& m)
{
    return {p.x * m[0][0] + p.y * m[1][0] + p.z * m[2][0] + m[3][0],
            p.x * m[0][1] + p.y * m[1][1] + p.z * m[2][1] + m[3][1],
            p.x * m[0][2] + p.y * m[1][2] + p.z * m[2][2] + m[3][2]};
}

// For a matrix that turns, scales and moves.
Matrix Inverse(const Matrix& m)
{
    const auto minor = [&m](int r, int c) {
        const int r1 = (r + 1) % 3, r2 = (r + 2) % 3, c1 = (c + 1) % 3, c2 = (c + 2) % 3;
        return m[r1][c1] * m[r2][c2] - m[r1][c2] * m[r2][c1];
    };
    const float size = m[0][0] * minor(0, 0) + m[0][1] * minor(0, 1) + m[0][2] * minor(0, 2);
    Matrix out{};
    if (std::fabs(size) < 1e-8f) {
        return out;
    }
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            out[r][c] = minor(c, r) / size;
        }
    }
    for (int c = 0; c < 3; ++c) {
        out[3][c] = -(m[3][0] * out[0][c] + m[3][1] * out[1][c] + m[3][2] * out[2][c]);
    }
    out[3][3] = 1.0f;
    return out;
}

struct Bones {
    explicit Bones(const UObject* mesh)
        : list(ArrayAt(mesh, offsets::kMeshBones)), rest(ArrayAt(mesh, offsets::kMeshInverseRest))
    {
    }

    bool Whole() const { return list.count > 0 && list.count == rest.count; }
    std::int32_t Parent(std::int32_t bone) const
    {
        return sdk::ue::Read<std::int32_t>(list.data, Entry(bone) + offsets::kMeshBoneParent);
    }
    Matrix Rest(std::int32_t bone) const
    {
        return sdk::ue::Read<Matrix>(rest.data, static_cast<std::size_t>(bone) * sizeof(Matrix));
    }
    // A parent always comes before its children.
    bool Under(std::int32_t bone, std::int32_t top) const
    {
        while (bone > top) {
            bone = Parent(bone);
        }
        return bone == top;
    }

    Array list;
    Array rest;

private:
    static std::size_t Entry(std::int32_t bone) { return static_cast<std::size_t>(bone) * offsets::kMeshBoneSize; }
};

// Deacon's bone to use for one he doesn't have. Those are small helpers along the arms and legs, so it's the bone on
// the same limb that leaves the skin around it closest to where the limb itself would put it.
std::int32_t StandIn(const Bones& own, std::int32_t bone, std::int32_t limb, const Bones& lead, std::int32_t leadLimb)
{
    constexpr float kReach = 8.0f;
    const Matrix out = Inverse(own.Rest(bone));
    const FVector spots[] = {Through({0, 0, 0}, out), Through({kReach, 0, 0}, out), Through({0, kReach, 0}, out),
                             Through({0, 0, kReach}, out)};
    const Matrix limbIn = own.Rest(limb);
    const Matrix limbOut = Inverse(lead.Rest(leadLimb));
    const Matrix boneIn = own.Rest(bone);
    std::int32_t best = leadLimb;
    float least = std::numeric_limits<float>::max();
    for (std::int32_t i = leadLimb; i < lead.list.count; ++i) {
        if (!lead.Under(i, leadLimb)) {
            continue;
        }
        const Matrix boneOut = Inverse(lead.Rest(i));
        float off = 0.0f;
        for (const FVector& spot : spots) {
            const FVector want = Through(Through(spot, limbIn), limbOut);
            const FVector got = Through(Through(spot, boneIn), boneOut);
            off += std::hypot(want.x - got.x, want.y - got.y, want.z - got.z);
        }
        if (off < least) {
            least = off;
            best = i;
        }
    }
    return best;
}

// The game leaves a bone the body doesn't have where it stood in the rest pose, which stretches the skin on it.
void FillBones(UObject* part, const UObject* body)
{
    const Array map = ArrayAt(part, offsets::kMasterBoneMap);
    const UObject* mesh = Live(sdk::reflect::ReadObject(part, names::kSkeletalMesh));
    std::vector<std::int32_t> leads(static_cast<std::size_t>(std::max(map.count, 0)));
    if (!mesh || leads.empty()) {
        return;
    }
    std::memcpy(leads.data(), map.data, leads.size() * sizeof(leads[0]));
    if (std::ranges::find(leads, -1) == leads.end()) {
        return;
    }
    const Bones own(mesh);
    const Bones lead(body);
    if (!own.Whole() || !lead.Whole() || own.list.count != map.count) {
        return;
    }
    const std::vector<std::int32_t> named = leads;
    for (std::int32_t i = 0; i < own.list.count; ++i) {
        auto& at = leads[static_cast<std::size_t>(i)];
        if (at != -1) {
            continue;
        }
        std::int32_t limb = own.Parent(i);
        while (limb >= 0 && named[static_cast<std::size_t>(limb)] == -1) {
            limb = own.Parent(limb);
        }
        at = limb < 0 ? 0 : StandIn(own, i, limb, lead, named[static_cast<std::size_t>(limb)]);
    }
    std::memcpy(const_cast<std::byte*>(map.data), leads.data(), leads.size() * sizeof(leads[0]));
    Write(part, offsets::kMasterBoneMapVersion,
          sdk::ue::Read<std::int32_t>(part, offsets::kMasterBoneMapVersion) + 1);
}

using SkinFn = std::int64_t (*)(Array* matrices, UObject* part, void* resource, std::int32_t detail, void* extra,
                                void* other);
SkinFn realSkin = nullptr;

// The parts sit on Deacon's bones, and his whole body is scaled down to a newt's height. That alone would leave the
// newt's own skin too thin, so it's made bigger around each bone by as much as the body shrinks.
void Thicken(const Array& matrices, const UObject* part, const UObject* body, float size)
{
    const Array map = ArrayAt(part, offsets::kMasterBoneMap);
    const auto index = static_cast<std::size_t>(sdk::ue::Read<std::int32_t>(body, offsets::kPoseIndex) & 1);
    const Array pose = ArrayAt(body, offsets::kPoses + index * 2 * sizeof(void*));
    const float grow = 1.0f / size;
    for (std::int32_t i = 0; i < std::min(matrices.count, map.count); ++i) {
        const auto lead = sdk::ue::Read<std::int32_t>(map.data, static_cast<std::size_t>(i) * sizeof(std::int32_t));
        if (lead < 0 || lead >= pose.count) {
            continue;
        }
        const auto at = sdk::ue::Read<std::array<float, 3>>(
            pose.data, static_cast<std::size_t>(lead) * offsets::kPoseBoneSize + offsets::kPoseBonePlace);
        const std::size_t offset = static_cast<std::size_t>(i) * sizeof(Matrix);
        auto m = sdk::ue::Read<Matrix>(matrices.data, offset);
        for (std::size_t c = 0; c < 3; ++c) {
            m[0][c] *= grow;
            m[1][c] *= grow;
            m[2][c] *= grow;
            m[3][c] = (m[3][c] - at[c]) * grow + at[c];
        }
        Write(const_cast<std::byte*>(matrices.data), offset, m);
    }
}

std::int64_t SkinDetour(Array* matrices, UObject* part, void* resource, std::int32_t detail, void* extra, void* other)
{
    xt::hooks::Guard guard;
    const auto result = realSkin(matrices, part, resource, detail, extra, other);
    std::scoped_lock lock(sizedLock);
    if (sized.body && matrices->data && std::ranges::find(sized.parts, part) != sized.parts.end()) {
        Thicken(*matrices, part, sized.body, sized.size);
    }
    return result;
}

bool InstallSkin()
{
    static const bool hooked = [] {
        void* target = reinterpret_cast<void*>(sdk::engine::Resolve(offsets::kSkinMatrices).address);
        const bool made = target && xt::hooks::Create("SkinMatrices", target, &SkinDetour, &realSkin);
        if (!made) {
            xt::log::Error("model: the skin hook failed, so smaller bodies keep Deacon's height");
        }
        return made;
    }();
    return hooked;
}

std::optional<float> HipHeight(const UObject* mesh)
{
    const Bones bones(mesh);
    for (std::int32_t i = 0; bones.Whole() && i < bones.list.count; ++i) {
        const auto name = sdk::ue::Read<FName>(bones.list.data, static_cast<std::size_t>(i) * offsets::kMeshBoneSize);
        if (sdk::engine::NameEquals(name, names::kHips)) {
            return Through({0, 0, 0}, Inverse(bones.Rest(i))).z;
        }
    }
    return std::nullopt;
}

// 1 for a body as tall as Deacon's.
float SizeOf(const UObject* theirs, const UObject* mine)
{
    const auto own = theirs ? HipHeight(theirs) : std::nullopt;
    const auto lead = mine ? HipHeight(mine) : std::nullopt;
    if (!own || !lead || *own < 1.0f || *lead < 1.0f) {
        return 1.0f;
    }
    const float size = *own / *lead;
    return std::fabs(size - 1.0f) < 0.03f ? 1.0f : std::clamp(size, 0.3f, 3.0f);
}

std::optional<FVector> ScaleOf(const UObject* mesh)
{
    const auto* scale = sdk::reflect::FindProperty(sdk::ue::ClassOf(mesh), names::kRelativeScale);
    return scale ? std::optional(sdk::ue::Read<FVector>(mesh, static_cast<std::size_t>(sdk::ue::OffsetOf(scale))))
                 : std::nullopt;
}

void SetScale(UObject* mesh, const FVector& scale)
{
    const auto now = ScaleOf(mesh);
    if (!now || std::hypot(now->x - scale.x, now->y - scale.y, now->z - scale.z) < 0.001f) {
        return;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(mesh), names::kSetRelativeScale));
    if (params.SetVector(names::kNewScale, scale)) {
        sdk::call::Invoke(mesh, params);
    }
}

void FillParts(UObject* mesh)
{
    const UObject* body = Live(sdk::reflect::ReadObject(mesh, names::kSkeletalMesh));
    const Array parts = ArrayAt(mesh, offsets::kLookComponents);
    Sized next{{}, mesh, state.size};
    for (std::int32_t i = 0; body && i < parts.count; ++i) {
        UObject* part = Live(sdk::ue::Read<UObject*>(parts.data, static_cast<std::size_t>(i) * sizeof(UObject*)));
        if (part) {
            FillBones(part, body);
            next.parts.push_back(part);
        }
    }
    if (state.size == 1.0f) {
        return;
    }
    SetSized(std::move(next));
    SetScale(mesh, {state.scale.x * state.size, state.scale.y * state.size, state.scale.z * state.size});
}

bool SetSeen(UObject* mesh, bool seen)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(mesh), names::kSetVisibility));
    return params.SetBool(names::kNewVisibility, seen) && params.SetBool(names::kPropagateToChildren, false) &&
           sdk::call::Invoke(mesh, params);
}

const sdk::ue::UProperty* UpdateFlag()
{
    const sdk::ue::UProperty* flag = sdk::reflect::FindProperty(
        sdk::reflect::FindClass(names::kSkinnedMeshComponent), names::kMeshComponentUpdateFlag);
    const bool fits =
        flag && sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(flag)), names::kByteProperty);
    return fits ? flag : nullptr;
}

// A mesh that isn't drawn stops moving its bones unless it's told to go on, and the parts follow them.
void Conceal(UObject* mesh)
{
    const auto flag = static_cast<std::size_t>(sdk::ue::OffsetOf(UpdateFlag()));
    if (!state.unseen) {
        state.update = sdk::ue::Read<std::uint8_t>(mesh, flag);
        state.unseen = true;
    }
    Write(mesh, flag, *items_kit::Entry(names::kSkinnedMeshComponent, names::kMeshComponentUpdateFlag,
                                        names::kAlwaysTickPoseAndRefreshBones));
    if (sdk::reflect::ReadBool(mesh, names::kVisible).value_or(true)) {
        SetSeen(mesh, false);
    }
    // The game stops placing the feet of a body it hasn't drawn for a second, and both end up on one spot.
    Write(mesh, offsets::kLastDrawnTime, kAlwaysDrawn);
}

void Reveal(UObject* mesh)
{
    if (!state.unseen) {
        return;
    }
    Write(mesh, static_cast<std::size_t>(sdk::ue::OffsetOf(UpdateFlag())), state.update);
    SetSeen(mesh, true);
    Write(mesh, offsets::kLastDrawnTime, 0.0f);
    SetSized({});
    if (state.size != 1.0f) {
        SetScale(mesh, state.scale);
        state.size = 1.0f;
    }
    UObject* look = Live(sdk::reflect::ReadObject(mesh, names::kLook));
    if (state.asked && look && look == state.applied) {
        Write(look, offsets::kLookFlags, static_cast<std::uint8_t>(
            sdk::ue::Read<std::uint8_t>(look, offsets::kLookFlags) & ~offsets::kLookPartsNeedBones));
    }
    state.asked = false;
    state.unseen = false;
}

// For a look Deacon's animations don't fit. The game makes a look's other parts follow the body by bone name, so his
// own body stays on as the part that's animated and every part of the look follows it. SetLook reads the list before it
// returns, so the look only holds the changed one during the call.
bool DressOver(UObject* mesh, UObject* look)
{
    const UObject* own = LoadLook(state.original);
    const Array mine = own ? ArrayAt(own, offsets::kLookParts) : Array{};
    const auto body = own ? sdk::ue::Read<std::int32_t>(own, offsets::kLookMainPart) : -1;
    const Array theirs = ArrayAt(look, offsets::kLookParts);
    if (body < 0 || body >= mine.count || theirs.count <= 0) {
        return false;
    }
    using Part = std::array<std::byte, offsets::kLookPartSize>;
    std::vector<Part> parts{sdk::ue::Read<Part>(mine.data, static_cast<std::size_t>(body) * sizeof(Part))};
    for (std::int32_t i = 0; i < theirs.count; ++i) {
        const auto part = sdk::ue::Read<Part>(theirs.data, static_cast<std::size_t>(i) * sizeof(Part));
        const UObject* made = Live(sdk::ue::Read<UObject*>(part.data(), offsets::kLookPartMesh));
        if (made && PathOf(made).find(kGoreFolder) == std::string::npos) {
            parts.push_back(part);
        }
    }

    const float size = SizeOf(BodyOf(look), BodyOf(own));
    const auto flags = sdk::ue::Read<std::uint8_t>(look, offsets::kLookFlags);
    Write(look, offsets::kLookFlags, static_cast<std::uint8_t>(flags | offsets::kLookPartsNeedBones));
    const auto main = sdk::ue::Read<std::int32_t>(look, offsets::kLookMainPart);
    Write(look, offsets::kLookParts, parts.data());
    Write(look, offsets::kLookParts + offsets::kScriptArrayNum, static_cast<std::int32_t>(parts.size()));
    Write(look, offsets::kLookMainPart, std::int32_t{0});
    const bool dressed = Dress(mesh, look);
    Write(look, offsets::kLookParts, theirs.data);
    Write(look, offsets::kLookParts + offsets::kScriptArrayNum, theirs.count);
    Write(look, offsets::kLookMainPart, main);
    if (!dressed) {
        Write(look, offsets::kLookFlags, flags);
        return false;
    }
    state.asked = !(flags & offsets::kLookPartsNeedBones);
    if (size != 1.0f && InstallSkin()) {
        state.scale = ScaleOf(mesh).value_or(FVector{1.0f, 1.0f, 1.0f});
        state.size = size;
    }
    Conceal(mesh);
    FillParts(mesh);
    // Made before the stand-in bones were known, so it's made again.
    Write(mesh, offsets::kNeededBones, static_cast<std::uint8_t>(
        sdk::ue::Read<std::uint8_t>(mesh, offsets::kNeededBones) & ~offsets::kNeededBonesReady));
    return true;
}

// False while the game still loads him.
bool Dressed(UObject* mesh)
{
    return Live(sdk::reflect::ReadObject(mesh, names::kLook)) &&
           SkeletonOf(Live(sdk::reflect::ReadObject(mesh, names::kSkeletalMesh)));
}

const char* PutOn(UObject* mesh, std::string_view path)
{
    const UObject* current = sdk::reflect::ReadObject(mesh, names::kLook);
    if (current != state.applied) {
        state.original = PathOf(current);
        state.skeleton = SkeletonOf(Live(sdk::reflect::ReadObject(mesh, names::kSkeletalMesh)));
        state.applied = nullptr;
        xt::log::Info("model: the game's look is {}", state.original);
    }
    UObject* look = LoadLook(AssetPath(path));
    if (!look) {
        xt::log::Warn("model: could not load {}", path);
        return "The game couldn't load it.";
    }
    Reveal(mesh);
    const bool fits = Fits(SkeletonOf(BodyOf(look)), Live(state.skeleton));
    if (!(fits ? Dress(mesh, look) : DressOver(mesh, look))) {
        xt::log::Warn("model: SetLook didn't take {}", path);
        return "The game didn't take it.";
    }
    state.applied = look;
    state.path = path;
    xt::log::Info("model: wearing {}{}", path, fits ? "" : " over Deacon's own body");
    return nullptr;
}

}

const char* Missing()
{
    if (!sdk::engine::Resolve(offsets::kStaticLoadObject).address) {
        return "Needs StaticLoadObject. Not found in this game build.";
    }
    const bool found = HasFunction(names::kSkeletalMeshComponent, names::kSetLook) &&
                       HasFunction(names::kSkeletalMeshComponent, names::kSetPhysicsAsset) &&
                       HasProperty(names::kSkeletalMeshComponent, names::kLook) &&
                       HasProperty(names::kSkeletalMeshComponent, names::kSkeletalMesh) &&
                       HasProperty(names::kCharacter, names::kMesh) &&
                       HasProperty(names::kSkeletalMesh, names::kSkeleton) &&
                       HasProperty(names::kSkeleton, names::kRuntimeCompatibleSkeletons) &&
                       HasFunction(names::kSceneComponent, names::kSetVisibility) &&
                       HasFunction(names::kSceneComponent, names::kSetRelativeScale) &&
                       HasProperty(names::kSceneComponent, names::kRelativeScale) &&
                       HasProperty(names::kSceneComponent, names::kVisible) &&
                       UpdateFlag() &&
                       items_kit::Entry(names::kSkinnedMeshComponent, names::kMeshComponentUpdateFlag,
                                        names::kAlwaysTickPoseAndRefreshBones) &&
                       sdk::reflect::FindClass(names::kBendSkeletalMeshLookBase);
    return found ? nullptr : "Needs SkeletalMeshComponent.SetLook. Not found in this game build.";
}

const char* Wear(std::string_view path)
{
    UObject* mesh = CurrentMesh();
    if (!mesh) {
        return "No player yet.";
    }
    if (!Dressed(mesh)) {
        return "Deacon is still loading.";
    }
    state.refused.clear();
    state.again = Clock::now() + kRetry;
    return PutOn(mesh, path);
}

void Keep(std::string_view path)
{
    UObject* mesh = CurrentMesh();
    if (!mesh || path.empty() || path == state.refused) {
        return;
    }
    if (state.applied && state.path == path && sdk::reflect::ReadObject(mesh, names::kLook) == state.applied) {
        if (state.unseen) {
            Conceal(mesh);
            FillParts(mesh);
        }
        return;
    }
    const auto now = Clock::now();
    if (now < state.again || !Dressed(mesh)) {
        return;
    }
    state.again = now + kRetry;
    if (PutOn(mesh, path)) {
        state.refused = path;
    }
}

void Restore()
{
    UObject* mesh = CurrentMesh();
    if (mesh) {
        Reveal(mesh);
    }
    if (mesh && state.applied && sdk::reflect::ReadObject(mesh, names::kLook) == state.applied) {
        UObject* look = LoadLook(state.original);
        if (look && Dress(mesh, look)) {
            xt::log::Info("model: back to {}", state.original);
        } else {
            xt::log::Warn("model: could not put {} back", state.original);
        }
    }
    UObject* pawn = state.pawn;
    state = {};
    state.pawn = pawn;
}

}
