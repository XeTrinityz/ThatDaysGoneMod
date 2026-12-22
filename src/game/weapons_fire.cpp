#include "game/weapons_fire.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace tdgm::game::weapons_fire {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;
using weapons_kit::Call;
using weapons_kit::GunInHand;
using weapons_kit::Has;
using weapons_kit::WeaponClass;
using Path = std::span<const std::string_view>;
using Clock = std::chrono::steady_clock;

// Parts only change at a workbench, so the gun in hand is looked over again this often to catch a new one.
constexpr auto kRecheck = std::chrono::seconds(1);

// The rebuild bakes the shot delay from the live config, picking the focus or bike value when those apply. Writing
// the live config alone does nothing until the next bake, so the base config and the parts are changed instead.
constexpr Path kShotGapGun[] = {symbols::kShotGap, symbols::kBikeShotGap, symbols::kFocusShotGap,
                                symbols::kBikeFocusShotGap};
constexpr Path kShotGapPart[] = {symbols::kPartShotGap, symbols::kPartBikeShotGap, symbols::kPartFocusShotGap,
                                 symbols::kPartBikeFocusShotGap};

// A shot delay on a gun, or on a part of it, that was changed, and what it was.
struct Saved {
    UObject* object;
    UObject* gun;
    Path path;
    float value;
};

// The pawn whose reload rate was changed, the game's own rate and the one written over it.
struct Reload {
    UObject* pawn = nullptr;
    float game = 1.0f;
    float written = 0.0f;
};

// Game thread only.
std::vector<Saved> sped;
UObject* checkedGun = nullptr;
float checkedScale = 1.0f;
Clock::time_point nextCheck{};
Reload reload;

float ReloadScalar(const UObject* pawn)
{
    return sdk::ue::Read<float>(pawn, offsets::kPawnReloadSpeedScalar);
}

bool WriteReloadScalar(UObject* pawn, float value)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(pawn), names::kSetReloadSpeedScalar));
    return params.SetFloat(names::kScalar, value) && sdk::call::Invoke(pawn, params);
}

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

// Sets the delay to the game's value divided by the scale. The game's value is kept the first time it is seen.
bool Scale(UObject* object, UObject* gun, Path path, float scale)
{
    const auto value = sdk::reflect::ReadFloat(object, path);
    if (!value) {
        return false;
    }
    auto entry = std::ranges::find_if(sped, [object, path](const Saved& saved) {
        return saved.object == object && saved.path.data() == path.data();
    });
    if (entry == sped.end()) {
        entry = sped.insert(sped.end(), Saved{object, gun, path, *value});
    }
    const float target = entry->value / scale;
    return *value != target && sdk::reflect::WriteFloat(object, path, target);
}

void PutBackShots()
{
    std::vector<UObject*> guns;
    for (const Saved& entry : sped) {
        sdk::reflect::WriteFloat(entry.object, entry.path, entry.value);
        if (std::ranges::find(guns, entry.gun) == guns.end()) {
            guns.push_back(entry.gun);
        }
    }
    for (UObject* gun : guns) {
        Call(gun, names::kForceRebuildWeaponsConfig);
    }
    if (!guns.empty()) {
        xt::log::Info("rapid fire off for {} weapons", guns.size());
    }
    sped.clear();
    checkedGun = nullptr;
    checkedScale = 1.0f;
}

bool AreFloats(sdk::ue::UStruct* type, std::span<const Path> paths)
{
    return std::ranges::all_of(paths, [type](Path path) {
        return sdk::reflect::PathOffset(type, path, names::kFloatProperty).has_value();
    });
}

}

const char* MissingReloadSpeed()
{
    return Has(names::kBendPawn, names::kSetReloadSpeedScalar)
               ? nullptr
               : "Needs BendPawn.SetReloadSpeedScalar. Not found in this game build.";
}

const char* MissingRapidFire()
{
    const bool found = weapons_kit::HasInHand() && Has(names::kBendWeapon, names::kForceRebuildWeaponsConfig) &&
                       HardPoints() && AreFloats(WeaponClass(), kShotGapGun) &&
                       sdk::reflect::FindBoolPath(sdk::reflect::FindClass(names::kBendWeaponPart),
                                                  symbols::kPartShotGapFlag)
                           .has_value() &&
                       AreFloats(sdk::reflect::FindClass(names::kBendWeaponPart), kShotGapPart);
    return found ? nullptr : "Needs BendWeapon.WeaponConfig.CoreData.TimeBetweenShots. Not found in this game build.";
}

bool SetReloadSpeed(float scale)
{
    UObject* pawn = session::Pawn();
    if (scale == 1.0f) {
        // Only a rate still as it was left is put back. One the game set since is its own.
        if (reload.pawn && pawn == reload.pawn && ReloadScalar(pawn) == reload.written) {
            WriteReloadScalar(pawn, reload.game);
            xt::log::Info("reload speed off");
        }
        reload = {};
        return true;
    }
    if (!pawn) {
        return false;
    }
    // There is no getter, so the field is read. A value that is not the one written here came from the game.
    const float now = ReloadScalar(pawn);
    if (pawn != reload.pawn || now != reload.written) {
        if (pawn != reload.pawn) {
            xt::log::Info("reload speed on, game rate {}", now);
        }
        reload.pawn = pawn;
        reload.game = now;
    }
    const float target = reload.game * scale;
    if (now == target) {
        return true;
    }
    if (!WriteReloadScalar(pawn, target)) {
        return false;
    }
    reload.written = target;
    return true;
}

bool SetRapidFire(float scale)
{
    // Weapons that are gone, for example after a level change, are forgotten.
    std::erase_if(sped, [](const Saved& entry) {
        return !sdk::engine::IsLive(entry.object) || !sdk::engine::IsLive(entry.gun);
    });

    if (scale == 1.0f) {
        PutBackShots();
        return true;
    }
    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    const auto now = Clock::now();
    if (!gun || (gun == checkedGun && scale == checkedScale && now < nextCheck)) {
        return true;
    }
    checkedGun = gun;
    checkedScale = scale;
    nextCheck = now + kRecheck;

    bool changed = false;
    for (const Path path : kShotGapGun) {
        changed = Scale(gun, gun, path, scale) || changed;
    }
    // A part with its own core data replaces the gun's whole core data on a rebuild.
    for (UObject* part : PartsOf(gun)) {
        if (sdk::reflect::ReadBool(part, symbols::kPartShotGapFlag) != true) {
            continue;
        }
        for (const Path path : kShotGapPart) {
            changed = Scale(part, gun, path, scale) || changed;
        }
    }
    if (!changed) {
        return true;
    }
    xt::log::Info("rapid fire {}x for {}", scale, sdk::engine::ObjectName(gun));
    return Call(gun, names::kForceRebuildWeaponsConfig);
}

}
