#include "game/markers.h"

#include "game/items_kit.h"
#include "game/player_move.h"
#include "game/session.h"
#include "game/text.h"
#include "game/threats.h"
#include "game/threats_kill.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"
#include "xt/core/guard.h"
#include "xt/core/log.h"
#include "xt/features/feature.h"
#include "xt/ui/markers.h"

#include <imgui.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <format>
#include <mutex>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace tdgm::game::markers {
namespace {

namespace names = sdk::names;
using items_kit::HasFunction;
using items_kit::HasPath;
using items_kit::HasProperty;
using sdk::ue::FRotator;
using sdk::ue::FVector;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

constexpr const char* kName = "world";
constexpr const char* kHordesName = "hordes";
// The object table has hundreds of thousands of entries, so each frame looks through this many.
constexpr std::int32_t kSearchStep = 4096;
constexpr auto kSearchRest = std::chrono::seconds(2);
constexpr auto kDrawStep = std::chrono::milliseconds(30);
constexpr float kCentimetres = 100.0f;
// Crowd members this near each other's middle count as one horde.
constexpr float kHordeSpread = 4000.0f;

struct Look {
    ImU32 colour;
    const char* glyph;
    // How far over the spot the marker stands, so it doesn't cover what it's for.
    float lift;
};
constexpr std::array<Look, kKinds> kLooks{{
    {IM_COL32(255, 92, 122, 255), "skull", 110.0f},
    {IM_COL32(200, 120, 255, 255), "horde", 200.0f},
    {IM_COL32(255, 70, 70, 255), "flame", 120.0f},
    {IM_COL32(255, 160, 90, 255), "mask", 110.0f},
    {IM_COL32(255, 214, 120, 255), "paw", 90.0f},
    {IM_COL32(93, 217, 255, 255), "package", 20.0f},
    {IM_COL32(130, 160, 255, 255), "crosshair", 20.0f},
    {IM_COL32(255, 110, 60, 255), "trap", 20.0f},
    {IM_COL32(110, 231, 150, 255), "tree", 20.0f},
    {IM_COL32(255, 255, 255, 255), "book", 20.0f},
}};

struct Faction {
    std::string_view entry;
    Kind kind;
    const char* label;
};
// Friendly factions aren't here, so their people get no marker.
constexpr Faction kFactions[] = {
    {names::kAISwarmer, Kind::Freakers, "Swarmer"},
    {names::kAINewt, Kind::Freakers, "Newt"},
    {names::kAILootNewt, Kind::Freakers, "Loot Newt"},
    {names::kAIRagerBear, Kind::Freakers, "Rager"},
    {names::kAIFreakCougar, Kind::Freakers, "Infected Cougar"},
    {names::kAIFreakWolf, Kind::Freakers, "Runner"},
    {names::kAIFreakCrow, Kind::Freakers, "Crier"},
    {names::kAIFreakDeer, Kind::Freakers, "Infected Deer"},
    {names::kAIHorde, Kind::Freakers, "Swarmer"},
    {names::kAIScreamer, Kind::Freakers, "Screamer"},
    {names::kAIBreaker, Kind::Freakers, "Breaker"},
    {names::kAIReacher, Kind::Freakers, "Reacher"},
    {names::kAIBleacher, Kind::Freakers, "Bleacher"},
    {names::kAIBurster, Kind::Freakers, "Burster"},
    {names::kAISpitter, Kind::Freakers, "Spitter"},
    {names::kAIPreBerserk, Kind::Freakers, "Berserker"},
    {names::kAIBerserk, Kind::Freakers, "Berserker"},
    {names::kAICannibal, Kind::People, "Cannibal"},
    {names::kAIMarauder, Kind::People, "Marauder"},
    {names::kAIMilitia, Kind::People, "Militia"},
    {names::kAIRipper, Kind::People, "Ripper"},
    {names::kAIWolf, Kind::Animals, "Wolf"},
    {names::kAIBear, Kind::Animals, "Bear"},
    {names::kAICrow, Kind::Animals, "Crow"},
    {names::kAICougar, Kind::Animals, "Cougar"},
    {names::kAIDeer, Kind::Animals, "Deer"},
};

// Names a pickup without reading its memory, which the game may have freed since.
struct Weak {
    UObject* object = nullptr;
    std::int32_t index = -1;
    sdk::ue::FName name{};

    UObject* Get() const
    {
        if (!object || sdk::engine::ObjectAt(index) != object) {
            return nullptr;
        }
        const sdk::ue::FName now = sdk::ue::NameOf(object);
        return now.index == name.index && now.number == name.number ? object : nullptr;
    }
};

struct Pickup {
    Weak actor;
    Kind kind;
    FVector at;
    std::string label;
};

struct ScreenPoint {
    float x;
    float y;
};

// A camera's directions in the world.
struct Axes {
    FVector forward;
    FVector right;
    FVector up;
};

struct View {
    FVector location;
    Axes axes;
    // How far from the middle of the screen a slope of 1 off the camera's aim lands, as a share of the screen.
    ScreenPoint slope;
};

std::array<Rows, kKinds> rows{};

// Game thread only.
std::vector<Pickup> pickups;
std::vector<Pickup> next;
enum class Thing { Other, Pickup, Nest };
std::unordered_map<const UObject*, Thing> things;
std::unordered_map<const UObject*, std::pair<Kind, std::string>> items;
std::int32_t searchAt = 0;
Clock::time_point searchAgain;
Clock::time_point drawAgain;
// The markers on screen but the hordes', and which of them are on something that moves.
struct Mover {
    std::size_t marker;
    Weak actor;
    float lift;
};
std::vector<xt::markers::Marker> drawn;
std::vector<Mover> movers;
UObject* aiManager = nullptr;
bool shown = false;
bool faulted = false;

// What the game thread last saw through the camera, for the render thread. Empty while nothing should show.
std::mutex viewLock;
std::optional<View> view;

bool Wanted(Kind kind)
{
    const xt::Toggle* row = rows[static_cast<std::size_t>(kind)].shown;
    return row && row->On() && row->Blocked().empty();
}

float Metres(const FVector& a, const FVector& b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z) / kCentimetres;
}

std::optional<FVector> Location(UObject* actor)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kGetActorLocation));
    return sdk::call::Invoke(actor, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

float Dot(const FVector& a, const FVector& b)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Yaw turns from X toward Y.
Axes AxesOf(const FRotator& rotation)
{
    constexpr float kRadians = std::numbers::pi_v<float> / 180.0f;
    const float cp = std::cos(rotation.pitch * kRadians), sp = std::sin(rotation.pitch * kRadians);
    const float cy = std::cos(rotation.yaw * kRadians), sy = std::sin(rotation.yaw * kRadians);
    const float cr = std::cos(rotation.roll * kRadians), sr = std::sin(rotation.roll * kRadians);
    return {{cp * cy, cp * sy, sp},
            {sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp},
            {-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp}};
}

const sdk::ue::UProperty* ScreenResult(sdk::ue::UFunction* function)
{
    const sdk::ue::UProperty* point = sdk::reflect::FindProperty(function, names::kScreenLocation);
    const bool fits = threats::IsPropertyOf(point, names::kStructProperty) &&
                      sdk::ue::ElementSizeOf(point) == static_cast<std::int32_t>(sizeof(ScreenPoint));
    return fits ? point : nullptr;
}

sdk::ue::UFunction* ProjectFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kPlayerController),
                                      names::kProjectWorldLocationToScreen);
}

// Where the game itself draws a spot, in pixels.
std::optional<ScreenPoint> Project(const FVector& at)
{
    sdk::call::Params params(ProjectFunction());
    const sdk::ue::UProperty* point = ScreenResult(params.Function());
    if (!point || !params.SetVector(names::kWorldLocation, at) ||
        !sdk::call::Invoke(session::PlayerController(), params) ||
        !params.GetBool(names::kReturnValue).value_or(false)) {
        return std::nullopt;
    }
    return sdk::ue::Read<ScreenPoint>(params.Data(), static_cast<std::size_t>(sdk::ue::OffsetOf(point)));
}

std::optional<View> ReadView()
{
    UObject* camera = sdk::reflect::ReadObject(session::PlayerController(), names::kPlayerCameraManager);
    if (!sdk::engine::IsLive(camera)) {
        return std::nullopt;
    }
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kPlayerCameraManager);
    static const auto location = sdk::reflect::PathOffset(type, sdk::symbols::kViewLocation, names::kStructProperty);
    static const auto rotation = sdk::reflect::PathOffset(type, sdk::symbols::kViewRotation, names::kStructProperty);
    if (!location || !rotation) {
        return std::nullopt;
    }
    const auto eye = sdk::ue::Read<FVector>(camera, *location);
    const Axes axes = AxesOf(sdk::ue::Read<FRotator>(camera, *rotation));

    // The game doesn't use its field of view the way Unreal does, so the lens is measured with two spots ahead of the
    // camera, one straight on and one off to the side.
    constexpr float kAhead = 1000.0f;
    constexpr float kAside = 200.0f;
    const FVector ahead{eye.x + axes.forward.x * kAhead, eye.y + axes.forward.y * kAhead,
                        eye.z + axes.forward.z * kAhead};
    const auto middle = Project(ahead);
    const auto aside = Project({ahead.x + (axes.right.x + axes.up.x) * kAside,
                                ahead.y + (axes.right.y + axes.up.y) * kAside,
                                ahead.z + (axes.right.z + axes.up.z) * kAside});
    if (!middle || !aside || middle->x <= 0.0f || middle->y <= 0.0f) {
        return std::nullopt;
    }
    constexpr float kSlope = kAside / kAhead;
    const float width = middle->x * 2.0f;
    const float height = middle->y * 2.0f;
    return View{eye, axes,
                {(aside->x - middle->x) / width / kSlope, (aside->y - middle->y) / height / kSlope}};
}

const sdk::ue::UProperty* FactionResult()
{
    return sdk::reflect::FindProperty(
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPawn), names::kGetFactionType),
        names::kReturnValue);
}

// By the value of the game's enum.
const std::unordered_map<std::uint8_t, const Faction*>& Factions()
{
    static const auto known = [] {
        std::unordered_map<std::uint8_t, const Faction*> map;
        const sdk::ue::UProperty* result = FactionResult();
        for (const Faction& faction : kFactions) {
            if (const auto value =
                    result ? sdk::reflect::EnumValue(sdk::ue::EnumOf(result), faction.entry) : std::nullopt) {
                map.emplace(*value, &faction);
            }
        }
        return map;
    }();
    return known;
}

const Faction* FactionOf(UObject* pawn)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(pawn), names::kGetFactionType));
    const auto value = sdk::call::Invoke(pawn, params) ? params.GetByte(names::kReturnValue) : std::nullopt;
    const auto at = value ? Factions().find(*value) : Factions().end();
    return at == Factions().end() ? nullptr : at->second;
}

std::string LabelOf(const UObject* item)
{
    const sdk::ue::UProperty* name = sdk::reflect::FindProperty(sdk::ue::ClassOf(item), names::kDisplayName);
    std::string label =
        name && !text::Missing() ? text::Read(reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(name)) : "";
    return label.empty() ? "Loot" : label;
}

// What a pickup is and what to call it. Reading a name calls into the game, so it's kept for the rest of the search.
// Traps, bottles and things to throw are weapon items too, so only the types that are held to fight with count.
bool IsWeapon(const UObject* item)
{
    constexpr std::string_view kHeld[] = {
        names::kWeaponTypePistol,  names::kWeaponTypeSubMachineGun, names::kWeaponTypeShotgun,
        names::kWeaponTypeRifle,   names::kWeaponTypeAssault,       names::kWeaponTypeHeavyMachineGun,
        names::kWeaponTypeSniper,  names::kWeaponTypeCrossbow,      names::kWeaponTypeSpecial,
        names::kWeaponTypeMelee,
    };
    const auto type = items_kit::ReadByte(item, names::kInventoryWeaponItem, sdk::symbols::kWeaponItemType);
    return type && std::ranges::any_of(kHeld, [&type](std::string_view entry) {
        return items_kit::Entry(names::kInventoryWeaponItem, names::kWeaponType, entry) == type;
    });
}

// One that's armed on the ground, not one lying around to take.
bool IsSetTrap(const UObject* pickup)
{
    for (const sdk::ue::UStruct* type = sdk::ue::ClassOf(pickup); type; type = sdk::ue::SuperOf(type)) {
        const auto name = sdk::ue::NameOf(type);
        if (std::ranges::any_of(names::kSetTraps, [&name](std::string_view trap) {
                return sdk::engine::NameEquals(name, trap);
            })) {
            return true;
        }
    }
    return false;
}

std::pair<Kind, std::string> Judge(UObject* pickup)
{
    const bool plant = sdk::reflect::ReadBool(pickup, names::kIsAPlant).value_or(false);
    const UObject* item = sdk::call::CallGetter(pickup, names::kGetInventoryItem);
    if (!item) {
        return {plant ? Kind::Plants : Kind::Supplies, plant ? "Plant" : "Loot"};
    }
    const auto [it, added] = items.try_emplace(item);
    if (added) {
        static const auto collectible =
            items_kit::Entry(names::kInventoryItem, names::kBaseType, names::kBaseTypeCollectible);
        const auto type = items_kit::ReadByte(item, names::kInventoryItem, sdk::symbols::kItemBaseType);
        const Kind kind = type && type == collectible ? Kind::Collectibles
                          : plant                     ? Kind::Plants
                          : IsWeapon(item)            ? Kind::Weapons
                                                      : Kind::Supplies;
        it->second = {kind, LabelOf(item)};
    }
    if (IsSetTrap(pickup)) {
        const bool own = sdk::reflect::ReadBool(pickup, names::kFriendlyTrap).value_or(false);
        return {Kind::Traps, own ? "Your " + it->second.second : it->second.second};
    }
    return it->second;
}

// Alight or burned out.
bool Burned(const UObject* nest)
{
    return sdk::reflect::ReadBool(nest, names::kNestDestroyed).value_or(true) ||
           sdk::reflect::ReadBool(nest, names::kNestCompleted).value_or(true) ||
           sdk::reflect::ReadBool(nest, names::kBurningInitiated).value_or(true);
}

bool Taken(const UObject* pickup)
{
    return sdk::reflect::ReadBool(pickup, names::kDidPickup).value_or(true) ||
           sdk::reflect::ReadBool(pickup, names::kHidden).value_or(true);
}

void Search()
{
    const auto now = Clock::now();
    if (searchAt == 0) {
        if (now < searchAgain) {
            return;
        }
        // A class or an item can be unloaded and its memory used by another, so these only last one search.
        things.clear();
        items.clear();
    }
    const sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendInventoryPickup);
    const sdk::ue::UClass* nest = sdk::reflect::FindClass(names::kBendNest);
    const sdk::ue::UClass* level = sdk::reflect::FindClass(names::kLevel);
    const std::int32_t count = sdk::engine::ObjectCount();
    const std::int32_t end = std::min(count, searchAt + kSearchStep);
    for (; searchAt < end; ++searchAt) {
        UObject* object = sdk::engine::ObjectAt(searchAt);
        if (!object) {
            continue;
        }
        const auto [it, added] = things.try_emplace(sdk::ue::ClassOf(object), Thing::Other);
        if (added) {
            it->second = sdk::reflect::IsA(object, nest)   ? Thing::Nest
                         : sdk::reflect::IsA(object, type) ? Thing::Pickup
                                                           : Thing::Other;
        }
        // Only an actor placed in a level counts. Templates sit in a package or a class.
        if (it->second == Thing::Other || !sdk::ue::OuterOf(object) ||
            sdk::ue::ClassOf(sdk::ue::OuterOf(object)) != level) {
            continue;
        }
        const bool isNest = it->second == Thing::Nest;
        if (isNest ? Burned(object) : Taken(object)) {
            continue;
        }
        auto [kind, label] = isNest ? std::pair(Kind::Nests, std::string("Nest")) : Judge(object);
        if (const auto at = Location(object)) {
            next.push_back({{object, searchAt, sdk::ue::NameOf(object)}, kind, *at, std::move(label)});
        }
    }
    if (searchAt < count) {
        return;
    }
    static std::size_t logged = 0;
    if (next.size() != logged) {
        logged = next.size();
        xt::log::Info("markers: {} pickups and nests in the world", logged);
    }
    pickups = std::exchange(next, {});
    searchAt = 0;
    searchAgain = now + kSearchRest;
}

void Forget()
{
    pickups.clear();
    next.clear();
    searchAt = 0;
    searchAgain = {};
}

void Hide()
{
    if (!shown) {
        return;
    }
    shown = false;
    drawn.clear();
    movers.clear();
    xt::markers::Set(kName, {});
    xt::markers::Set(kHordesName, {});
    std::scoped_lock guard(viewLock);
    view.reset();
}

// Render thread.
bool OnScreen(const float* position, float& x, float& y)
{
    std::optional<View> from;
    {
        std::scoped_lock guard(viewLock);
        from = view;
    }
    if (!from) {
        return false;
    }
    const FVector to{position[0] - from->location.x, position[1] - from->location.y, position[2] - from->location.z};
    const float depth = Dot(to, from->axes.forward);
    if (depth < 1.0f) {
        return false;
    }
    x = 0.5f + Dot(to, from->axes.right) / depth * from->slope.x;
    y = 0.5f + Dot(to, from->axes.up) / depth * from->slope.y;
    return x >= 0.0f && x <= 1.0f && y >= 0.0f && y <= 1.0f;
}

class Drawing {
public:
    explicit Drawing(const FVector& player) : player_(player) {}

    bool Reaches(Kind kind, const FVector& at) const
    {
        return Metres(at, player_) <= rows[static_cast<std::size_t>(kind)].range->Value();
    }

    void Add(Kind kind, const FVector& at, std::string label, float health = -1.0f)
    {
        const Rows& row = rows[static_cast<std::size_t>(kind)];
        const Look& look = kLooks[static_cast<std::size_t>(kind)];
        xt::markers::Marker marker;
        marker.position[0] = at.x;
        marker.position[1] = at.y;
        marker.position[2] = at.z + look.lift;
        marker.colour = look.colour;
        marker.glyph = look.glyph;
        marker.label = std::move(label);
        marker.distance = Metres(at, player_);
        marker.bar = row.health && row.health->On() ? health : -1.0f;
        marker.show = xt::markers::Picked(*row.style);
        list.push_back(std::move(marker));
    }

    std::vector<xt::markers::Marker> list;

private:
    FVector player_;
};

void AddPawns(Drawing& drawing, const UObject* player)
{
    UObject* ai = threats::Live(aiManager, names::kBendAIManager);
    const auto npcs = ai ? sdk::reflect::ReadArray(ai, names::kNPCs) : std::nullopt;
    if (!npcs || !npcs->holdsObjects) {
        return;
    }
    // Copied first, since the calls below run game code that may change the list.
    std::vector<UObject*> controllers;
    for (std::int32_t i = 0; i < npcs->count; ++i) {
        controllers.push_back(npcs->ObjectAt(i));
    }
    const sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendPawn);
    for (UObject* controller : controllers) {
        if (!sdk::engine::IsLive(controller)) {
            continue;
        }
        UObject* pawn = sdk::reflect::ReadObject(controller, names::kPawn);
        if (!sdk::engine::IsLive(pawn) || pawn == player || !sdk::reflect::IsA(pawn, type) ||
            sdk::reflect::ReadBool(pawn, names::kHidden).value_or(true)) {
            continue;
        }
        const float health = sdk::reflect::ReadFloat(pawn, names::kHealth).value_or(0.0f);
        const Faction* faction = health > 0.0f ? FactionOf(pawn) : nullptr;
        const auto at = faction && Wanted(faction->kind) ? Location(pawn) : std::nullopt;
        if (!at || !drawing.Reaches(faction->kind, *at)) {
            continue;
        }
        const float most = sdk::reflect::ReadFloat(pawn, names::kMaxHealth).value_or(0.0f);
        drawing.Add(faction->kind, *at, faction->label,
                    most > 0.0f ? std::clamp(health / most, 0.0f, 1.0f) : -1.0f);
        movers.push_back({drawing.list.size() - 1, {pawn, sdk::ue::InternalIndexOf(pawn), sdk::ue::NameOf(pawn)}, kLooks[static_cast<std::size_t>(faction->kind)].lift});
    }
}

// One marker for each horde. A marker on every member would cover the screen.
void AddHordes(Drawing& drawing)
{
    struct Horde {
        FVector middle;
        int count;
    };
    std::vector<Horde> hordes;
    for (const FVector& at : threats_kill::CrowdPositions()) {
        const auto near = std::ranges::find_if(hordes, [&at](const Horde& horde) {
            return std::hypot(at.x - horde.middle.x, at.y - horde.middle.y) < kHordeSpread;
        });
        if (near == hordes.end()) {
            hordes.push_back({at, 1});
            continue;
        }
        ++near->count;
        const float share = 1.0f / static_cast<float>(near->count);
        near->middle.x += (at.x - near->middle.x) * share;
        near->middle.y += (at.y - near->middle.y) * share;
        near->middle.z += (at.z - near->middle.z) * share;
    }
    for (const Horde& horde : hordes) {
        if (drawing.Reaches(Kind::Hordes, horde.middle)) {
            drawing.Add(Kind::Hordes, horde.middle, std::format("Horde of {}", horde.count));
        }
    }
}

void AddPickups(Drawing& drawing)
{
    for (const Pickup& pickup : pickups) {
        if (!Wanted(pickup.kind) || !drawing.Reaches(pickup.kind, pickup.at)) {
            continue;
        }
        const UObject* actor = pickup.actor.Get();
        if (actor && !(pickup.kind == Kind::Nests ? Burned(actor) : Taken(actor))) {
            drawing.Add(pickup.kind, pickup.at, pickup.label);
        }
    }
}

void MovePawns()
{
    for (const Mover& mover : movers) {
        UObject* pawn = mover.actor.Get();
        const auto at = pawn ? Location(pawn) : std::nullopt;
        if (at) {
            auto& position = drawn[mover.marker].position;
            position[0] = at->x;
            position[1] = at->y;
            position[2] = at->z + mover.lift;
        }
    }
    if (!movers.empty()) {
        xt::markers::Set(kName, drawn);
    }
}

void Run()
{
    const bool pawns = Wanted(Kind::Freakers) || Wanted(Kind::People) || Wanted(Kind::Animals);
    const bool finds = Wanted(Kind::Nests) || Wanted(Kind::Supplies) || Wanted(Kind::Weapons) || Wanted(Kind::Traps) ||
                       Wanted(Kind::Plants) || Wanted(Kind::Collectibles);
    const bool hordes = Wanted(Kind::Hordes);
    UObject* player = session::Pawn();
    if (!(pawns || finds || hordes) || !sdk::engine::IsLive(player)) {
        Forget();
        return Hide();
    }
    if (finds) {
        Search();
    } else {
        Forget();
    }

    const auto seen = ReadView();
    // The map and the pause menu stop the game and draw over the world.
    if (!seen || player_move::Paused(player)) {
        return Hide();
    }
    {
        // Every frame, or the markers shake as the camera turns.
        std::scoped_lock guard(viewLock);
        view = seen;
    }
    shown = true;

    const auto at = Location(player);
    if (!at) {
        return Hide();
    }
    // What moves is placed every frame, or its marker stutters behind it.
    Drawing crowd(*at);
    if (hordes) {
        AddHordes(crowd);
    }
    xt::markers::Set(kHordesName, std::move(crowd.list));

    const auto now = Clock::now();
    if (now < drawAgain) {
        return MovePawns();
    }
    drawAgain = now + kDrawStep;
    movers.clear();
    Drawing drawing(*at);
    if (pawns) {
        AddPawns(drawing, player);
    }
    if (finds) {
        AddPickups(drawing);
    }
    drawn = std::move(drawing.list);
    xt::markers::Set(kName, drawn);
}

const char* MissingView()
{
    const bool found = HasPath(names::kPlayerCameraManager, sdk::symbols::kViewLocation, names::kStructProperty) &&
                       HasPath(names::kPlayerCameraManager, sdk::symbols::kViewRotation, names::kStructProperty) &&
                       ScreenResult(ProjectFunction()) &&
                       HasFunction(names::kGameplayStatics, names::kIsGamePaused) &&
                       HasFunction(names::kActor, names::kGetActorLocation);
    return found ? nullptr : "Needs PlayerCameraManager.CameraCache. Not found in this game build.";
}

}

const char* MissingPawns()
{
    if (const char* reason = MissingView()) {
        return reason;
    }
    const bool found = HasProperty(names::kBendAIManager, names::kNPCs) && HasProperty(names::kController, names::kPawn) &&
                       HasProperty(names::kActor, names::kHidden) && HasProperty(names::kBendPawn, names::kHealth) &&
                       FactionResult() && !Factions().empty();
    return found ? nullptr : "Needs BendAIManager.m_NPCs and BendPawn.GetFactionType. Not found in this game build.";
}

const char* MissingHordes()
{
    const char* reason = MissingView();
    return reason ? reason : threats_kill::MissingCrowd();
}

const char* MissingPickups()
{
    if (const char* reason = MissingView()) {
        return reason;
    }
    const bool found = HasFunction(names::kBendInventoryPickup, names::kGetInventoryItem) &&
                       HasProperty(names::kBendInventoryPickup, names::kDidPickup) &&
                       HasProperty(names::kBendInventoryPickup, names::kIsAPlant) &&
                       HasProperty(names::kActor, names::kHidden) && sdk::reflect::FindClass(names::kLevel);
    return found ? nullptr : "Needs BendInventoryPickup.GetInventoryItem. Not found in this game build.";
}

const char* MissingNests()
{
    if (const char* reason = MissingPickups()) {
        return reason;
    }
    const bool found = HasProperty(names::kBendNest, names::kNestDestroyed) &&
                       HasProperty(names::kBendNest, names::kNestCompleted) &&
                       HasProperty(names::kBendNest, names::kBurningInitiated);
    return found ? nullptr : "Needs BendNest.NestCompleted. Not found in this game build.";
}

void Use(const std::array<Rows, kKinds>& each)
{
    rows = each;
    xt::markers::SetProjector(&OnScreen);
}

void Update()
{
    if (faulted || xt::guard::Run("markers", [] { Run(); })) {
        return;
    }
    faulted = true;
    xt::log::Error("markers faulted and stay off until the game restarts");
    Hide();
}

}
