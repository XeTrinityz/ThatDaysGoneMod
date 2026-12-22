#include "game/weapons_sway.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/weapons_kit.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <iterator>
#include <span>
#include <string_view>
#include <vector>

namespace tdgm::game::weapons_sway {
namespace {

namespace names = sdk::names;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;
using weapons_kit::GunInHand;
using weapons_kit::WeaponClass;
using Path = std::span<const std::string_view>;

// Aiming reads these straight from the live config when it starts, so nothing bakes them.
constexpr Path kSway[] = {symbols::kAimSway, symbols::kAimSwayCrouching};

// A gun whose aim sway was zeroed, and the game's values. Zero means that one was not touched.
struct Stilled {
    UObject* gun;
    std::array<float, std::size(kSway)> values{};
};

// Game thread only.
std::vector<Stilled> stilled;

}

const char* MissingNoSway()
{
    const bool found = weapons_kit::HasInHand() && std::ranges::all_of(kSway, [](Path path) {
                           return sdk::reflect::PathOffset(WeaponClass(), path, names::kFloatProperty).has_value();
                       });
    return found ? nullptr : "Needs BendWeapon.CurWeaponConfig.CoreData.fWeaponSway. Not found in this game build.";
}

bool SetNoSway(bool on)
{
    std::erase_if(stilled, [](const Stilled& entry) { return !sdk::engine::IsLive(entry.gun); });

    if (!on) {
        // Writing the values back is enough. A rebuild would also clear Infinite Clip on the gun for a frame.
        std::size_t guns = 0;
        for (const Stilled& entry : stilled) {
            bool touched = false;
            for (std::size_t i = 0; i < std::size(kSway); ++i) {
                // A value that is not 0 any more was already put back by a rebuild.
                if (entry.values[i] != 0.0f && sdk::reflect::ReadFloat(entry.gun, kSway[i]) == 0.0f) {
                    sdk::reflect::WriteFloat(entry.gun, kSway[i], entry.values[i]);
                }
                touched = touched || entry.values[i] != 0.0f;
            }
            if (touched) {
                ++guns;
            }
        }
        if (guns != 0) {
            xt::log::Info("no sway off for {} weapons, shows on the next aim", guns);
        }
        stilled.clear();
        return true;
    }

    if (!session::Pawn()) {
        return false;
    }
    UObject* gun = GunInHand();
    if (!gun) {
        return true;
    }
    auto entry = std::ranges::find(stilled, gun, &Stilled::gun);
    const bool fresh = entry == stilled.end();
    if (fresh) {
        entry = stilled.insert(stilled.end(), Stilled{gun});
    }
    bool changed = false;
    for (std::size_t i = 0; i < std::size(kSway); ++i) {
        const auto value = sdk::reflect::ReadFloat(gun, kSway[i]);
        if (!value) {
            return false;
        }
        if (*value == 0.0f) {
            continue;
        }
        if (!sdk::reflect::WriteFloat(gun, kSway[i], 0.0f)) {
            return false;
        }
        // A rebuild brings the game's value back, so the newest one is kept for off.
        entry->values[i] = *value;
        changed = true;
    }
    if (fresh && changed) {
        xt::log::Info("no sway on for {}, shows on the next aim", sdk::engine::ObjectName(gun));
    }
    return true;
}

}
