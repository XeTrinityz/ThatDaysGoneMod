#include "game/flashlight.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <array>
#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace tdgm::game::flashlight {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// One light property and the setter that also tells the renderer.
struct Setting {
    std::string_view property;
    std::string_view setter;
    std::string_view parameter;
    // Game thread only. The game's value, and what we last wrote over it.
    bool known = false;
    float stock = 0.0f;
    float written = 0.0f;
};

// Game thread only.
Setting intensity{names::kIntensity, names::kSetIntensity, names::kNewIntensity};
Setting outerCone{names::kOuterConeAngle, names::kSetOuterConeAngle, names::kNewOuterConeAngle};
Setting innerCone{names::kInnerConeAngle, names::kSetInnerConeAngle, names::kNewInnerConeAngle};
Setting radius{names::kAttenuationRadius, names::kSetAttenuationRadius, names::kNewRadius};

Setting* const kAll[] = {&intensity, &outerCone, &innerCone, &radius};
Setting* const kBrightness[] = {&intensity};
// The inner cone follows the outer one so the beam keeps its soft edge.
Setting* const kWidth[] = {&outerCone, &innerCone};
Setting* const kReach[] = {&radius};

// By Beam, for the log.
constexpr std::array<std::string_view, 3> kBeamNames{"brightness", "width", "reach"};

// Game thread only.
UObject* light = nullptr;
std::array<float, 3> loggedScale{1.0f, 1.0f, 1.0f};

// The spot light the player's flashlight blueprint hands the pawn through SetFlashlightRef.
UObject* Light()
{
    UObject* found = nullptr;
    if (UObject* pawn = session::Pawn()) {
        found = sdk::ue::Read<UObject*>(pawn, sdk::offsets::kPlayerFlashlight);
        if (!sdk::engine::IsLive(found) ||
            !sdk::reflect::IsA(found, sdk::reflect::FindClass(names::kSpotLightComponent))) {
            found = nullptr;
        }
    }
    if (found != light) {
        light = found;
        for (Setting* setting : kAll) {
            setting->known = false;
        }
        if (found) {
            xt::log::Info("flashlight {}", sdk::engine::ObjectName(found));
        }
    }
    return light;
}

bool Apply(UObject* target, Setting& setting, float scale)
{
    const std::optional<float> current = sdk::reflect::ReadFloat(target, setting.property);
    if (!current) {
        return false;
    }
    // A value we did not write is the game's own, so it is the new stock.
    if (!setting.known || *current != setting.written) {
        setting.stock = *current;
        setting.known = true;
    }
    const float wanted = setting.stock * scale;
    if (*current != wanted) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(target), setting.setter));
        if (!params.SetFloat(setting.parameter, wanted) || !sdk::call::Invoke(target, params)) {
            return false;
        }
    }
    setting.written = wanted;
    return true;
}

std::span<Setting* const> SettingsOf(Beam beam)
{
    switch (beam) {
    case Beam::Brightness:
        return kBrightness;
    case Beam::Width:
        return kWidth;
    case Beam::Reach:
        return kReach;
    }
    return {};
}

}

const char* MissingFlashlight()
{
    auto* type = sdk::reflect::FindClass(names::kSpotLightComponent);
    for (const Setting* setting : kAll) {
        if (!sdk::reflect::FindProperty(type, setting->property) ||
            !sdk::reflect::FindFunction(type, setting->setter)) {
            return "Needs the SpotLightComponent setters. Not found in this game build.";
        }
    }
    return nullptr;
}

bool SetScale(Beam beam, float scale)
{
    UObject* target = Light();
    if (!target) {
        // With no flashlight there is nothing to put back.
        return scale == 1.0f;
    }
    for (Setting* setting : SettingsOf(beam)) {
        if (!Apply(target, *setting, scale)) {
            return false;
        }
    }
    const auto index = static_cast<std::size_t>(beam);
    if (scale != loggedScale[index]) {
        loggedScale[index] = scale;
        xt::log::Info("flashlight {} {}x", kBeamNames[index], scale);
    }
    return true;
}

}
