#include "game/progress_xp.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "sdk/symbols.h"

#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>

namespace tdgm::game::progress_xp {
namespace {

namespace names = sdk::names;
namespace symbols = sdk::symbols;
using sdk::ue::UObject;

// Game thread only. The data asset is shared and outlives the pawn, so its own values are kept to put back.
UObject* scaledData = nullptr;
std::array<float, std::size(symbols::kXpMultipliers)> original{};
float appliedScale = 1.0f;
bool layoutWarned = false;

void PutBack()
{
    if (sdk::engine::IsLive(scaledData)) {
        for (std::size_t i = 0; i < original.size(); ++i) {
            sdk::reflect::WriteFloat(scaledData, symbols::kXpMultipliers[i], original[i]);
        }
        xt::log::Info("xp scale put back on {}", sdk::engine::ObjectName(scaledData));
    }
    scaledData = nullptr;
    appliedScale = 1.0f;
}

bool Remember(UObject* data)
{
    for (std::size_t i = 0; i < original.size(); ++i) {
        const auto value = sdk::reflect::ReadFloat(data, symbols::kXpMultipliers[i]);
        if (!value) {
            return false;
        }
        original[i] = *value;
    }
    scaledData = data;
    appliedScale = 1.0f;
    return true;
}

}

const char* MissingXpScale()
{
    bool found = sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPlayerPawn),
                                            names::kDifficultyDataAsset) != nullptr;
    sdk::ue::UClass* data = sdk::reflect::FindClass(names::kBendDifficultyData);
    for (const auto path : symbols::kXpMultipliers) {
        found = found && sdk::reflect::PathOffset(data, path, names::kFloatProperty).has_value();
    }
    return found ? nullptr : "Needs BendDifficultyData.ExperienceMultiplier. Not found in this game build.";
}

bool SetXpScale(float scale)
{
    if (std::fabs(scale - 1.0f) < 0.01f) {
        PutBack();
        return true;
    }
    UObject* data = sdk::reflect::ReadObject(session::Pawn(), names::kDifficultyDataAsset);
    if (!sdk::engine::IsLive(data)) {
        return false;
    }
    if (data != scaledData) {
        PutBack();
        if (!Remember(data)) {
            if (!layoutWarned) {
                layoutWarned = true;
                xt::log::Warn("xp scale: {} has no ExperienceMultiplier", sdk::engine::ObjectName(data));
            }
            return false;
        }
    }
    if (scale == appliedScale) {
        return true;
    }
    // Earned XP is multiplied by the entry for the current difficulty, so scaling all six covers a difficulty change.
    for (std::size_t i = 0; i < original.size(); ++i) {
        sdk::reflect::WriteFloat(data, symbols::kXpMultipliers[i], original[i] * scale);
    }
    appliedScale = scale;
    xt::log::Info("xp scale {:.1f}x on {}, normal was {:.2f}", scale, sdk::engine::ObjectName(data), original[1]);
    return true;
}

}
