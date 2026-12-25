#include "game/weapons_handling.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace tdgm::game::weapons_handling {
namespace {

namespace names = sdk::names;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;
using weapons_kit::Call;
using weapons_kit::GunInHand;
using weapons_kit::WeaponClass;
using Path = std::span<const std::string_view>;
using Clock = std::chrono::steady_clock;

// Parts only change at a workbench, so the gun in hand is looked over again this often to catch a new one.
constexpr auto kRecheck = std::chrono::seconds(1);

// A value that is set to another one on the same object instead of to zero.
struct Pin {
    Path from;
    Path to;
};

// Values a part brings when its override flag is set. The whole group replaces the gun's own on a rebuild.
struct Override {
    Path flag;
    std::span<const Path> values;
    std::span<const Pin> pins;
};

struct Tweak {
    // For the log.
    const char* name;
    std::span<const Path> gun;
    std::span<const Override> parts;
    std::span<const Pin> pins;
};

constexpr Path kRecoilGun[] = {
    symbols::kRecoilUpMin,    symbols::kRecoilUpMax,     symbols::kRecoilRightMin,
    symbols::kRecoilRightMax, symbols::kRecoilShakeSide, symbols::kRecoilShakeUp,
};
constexpr Path kRecoilUpPart[] = {symbols::kPartRecoilUpMin, symbols::kPartRecoilUpMax};
constexpr Path kRecoilRightPart[] = {symbols::kPartRecoilRightMin, symbols::kPartRecoilRightMax};
constexpr Path kRecoilShakePart[] = {symbols::kPartRecoilShakeSide, symbols::kPartRecoilShakeUp};
constexpr Override kRecoilParts[] = {
    {symbols::kPartRecoilUpFlag, kRecoilUpPart},
    {symbols::kPartRecoilRightFlag, kRecoilRightPart},
    {symbols::kPartRecoilShakeFlag, kRecoilShakePart},
};
constexpr Tweak kRecoil{"no recoil", kRecoilGun, kRecoilParts};

constexpr Path kSpreadGun[] = {
    symbols::kSpreadMin,     symbols::kSpreadMax,     symbols::kSpreadGrowth,
    symbols::kBikeSpreadMin, symbols::kBikeSpreadMax, symbols::kBikeSpreadGrowth,
};
constexpr Path kSpreadPart[] = {symbols::kPartSpreadMin, symbols::kPartSpreadMax, symbols::kPartSpreadGrowth};
// The crosshair grows from its min size to its max size as accuracy drops. With both the same it stays tight.
constexpr Pin kReticleGun[] = {
    {symbols::kReticleMin, symbols::kReticleMax},
    {symbols::kBikeReticleMin, symbols::kBikeReticleMax},
};
constexpr Pin kReticlePart[] = {{symbols::kPartReticleMin, symbols::kPartReticleMax}};
constexpr Override kSpreadParts[] = {{symbols::kPartSpreadFlag, kSpreadPart, kReticlePart}};
constexpr Tweak kSpread{"no spread", kSpreadGun, kSpreadParts, kReticleGun};

// A value on a gun, or on a part of it, that was changed, and what it was.
struct Saved {
    UObject* object;
    UObject* gun;
    Path path;
    float value;
};

struct State {
    std::vector<Saved> saved;
    // The gun in hand when it was last looked over, and when to look again.
    UObject* gun = nullptr;
    Clock::time_point next{};
};

// Game thread only.
State recoil;
State spread;

// The enum behind the hard point a part sits on. Null when it is missing.
const UObject* HardPoints()
{
    const sdk::ue::UProperty* param = sdk::reflect::FindProperty(
        sdk::reflect::FindFunction(WeaponClass(), names::kFindWeaponPart), names::kHardPoint);
    return param ? sdk::ue::EnumOf(param) : nullptr;
}

// Each part sits on its own hard point, so one lookup per hard point finds them all.
std::vector<UObject*> PartsOf(UObject* gun)
{
    std::vector<UObject*> parts;
    sdk::ue::UFunction* find = sdk::reflect::FindFunction(sdk::ue::ClassOf(gun), names::kFindWeaponPart);
    const UObject* hardPoints = HardPoints();
    if (!find || !hardPoints) {
        return parts;
    }
    const std::int32_t count = sdk::ue::EnumCountOf(hardPoints);
    for (std::int32_t i = 0; i < count; ++i) {
        sdk::call::Params params(find);
        if (!params.SetByte(names::kHardPoint, sdk::ue::EnumEntryOf(hardPoints, i).value) ||
            !sdk::call::Invoke(gun, params)) {
            continue;
        }
        if (UObject* part = params.GetUObject(names::kReturnValue)) {
            parts.push_back(part);
        }
    }
    return parts;
}

// Sets the value and remembers what it was the first time. The gun takes it up on its next rebuild.
bool Set(State& state, UObject* object, UObject* gun, Path path, float target)
{
    const auto value = sdk::reflect::ReadFloat(object, path);
    if (!value || *value == target || !sdk::reflect::WriteFloat(object, path, target)) {
        return false;
    }
    const bool known = std::ranges::any_of(state.saved, [object, path](const Saved& entry) {
        return entry.object == object && entry.path.data() == path.data();
    });
    if (!known) {
        state.saved.push_back({object, gun, path, *value});
    }
    return true;
}

bool SetAll(State& state, UObject* object, UObject* gun, std::span<const Path> values, std::span<const Pin> pins)
{
    bool changed = false;
    for (const Path path : values) {
        changed = Set(state, object, gun, path, 0.0f) || changed;
    }
    for (const Pin& pin : pins) {
        if (const auto from = sdk::reflect::ReadFloat(object, pin.from)) {
            changed = Set(state, object, gun, pin.to, *from) || changed;
        }
    }
    return changed;
}

void PutBack(const Tweak& tweak, State& state)
{
    std::vector<UObject*> guns;
    for (const Saved& entry : state.saved) {
        sdk::reflect::WriteFloat(entry.object, entry.path, entry.value);
        if (std::ranges::find(guns, entry.gun) == guns.end()) {
            guns.push_back(entry.gun);
        }
    }
    for (UObject* gun : guns) {
        Call(gun, names::kForceRebuildWeaponsConfig);
    }
    if (!guns.empty()) {
        xt::log::Info("{} off for {} weapons", tweak.name, guns.size());
    }
    state.saved.clear();
    state.gun = nullptr;
}

bool Apply(const Tweak& tweak, State& state, bool on)
{
    // Weapons that are gone, for example after a level change, are forgotten.
    std::erase_if(state.saved, [](const Saved& entry) {
        return !sdk::engine::IsLive(entry.object) || !sdk::engine::IsLive(entry.gun);
    });

    if (!on) {
        PutBack(tweak, state);
        return true;
    }
    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    const auto now = Clock::now();
    if (!gun || (gun == state.gun && now < state.next)) {
        return true;
    }
    state.gun = gun;
    state.next = now + kRecheck;

    bool changed = SetAll(state, gun, gun, tweak.gun, tweak.pins);
    for (UObject* part : PartsOf(gun)) {
        for (const Override& group : tweak.parts) {
            if (sdk::reflect::ReadBool(part, group.flag) == true) {
                changed = SetAll(state, part, gun, group.values, group.pins) || changed;
            }
        }
    }
    if (!changed) {
        return true;
    }
    xt::log::Info("{} on for {}", tweak.name, sdk::engine::ObjectName(gun));
    return Call(gun, names::kForceRebuildWeaponsConfig);
}

bool HasBase()
{
    return weapons_kit::HasInHand() && weapons_kit::Has(names::kBendWeapon, names::kForceRebuildWeaponsConfig);
}

bool IsFloat(sdk::ue::UStruct* type, Path path)
{
    return sdk::reflect::PathOffset(type, path, names::kFloatProperty).has_value();
}

bool AreFloats(sdk::ue::UStruct* type, std::span<const Path> values, std::span<const Pin> pins)
{
    return std::ranges::all_of(values, [type](Path path) { return IsFloat(type, path); }) &&
           std::ranges::all_of(pins,
                               [type](const Pin& pin) { return IsFloat(type, pin.from) && IsFloat(type, pin.to); });
}

bool Found(const Tweak& tweak)
{
    sdk::ue::UClass* gunClass = WeaponClass();
    sdk::ue::UClass* partClass = sdk::reflect::FindClass(names::kBendWeaponPart);
    return HasBase() && HardPoints() && AreFloats(gunClass, tweak.gun, tweak.pins) &&
           std::ranges::all_of(tweak.parts, [partClass](const Override& group) {
               return sdk::reflect::FindBoolPath(partClass, group.flag).has_value() &&
                      AreFloats(partClass, group.values, group.pins);
           });
}

}

const char* MissingNoRecoil()
{
    return Found(kRecoil) ? nullptr : "Needs BendWeapon.WeaponConfig.RecoilUpData. Not found in this game build.";
}

const char* MissingNoSpread()
{
    return Found(kSpread) ? nullptr : "Needs BendWeapon.WeaponConfig.AimedAccuracy. Not found in this game build.";
}

bool SetNoRecoil(bool on)
{
    return Apply(kRecoil, recoil, on);
}

bool SetNoSpread(bool on)
{
    return Apply(kSpread, spread, on);
}

}
