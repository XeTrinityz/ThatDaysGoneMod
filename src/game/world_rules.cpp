#include "game/world_rules.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "game/threats.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <array>
#include <cstdint>

namespace tdgm::game::world_rules {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

struct Level {
    std::string_view entry;
    std::string_view label;
};

// Easiest first. The enum puts Hard II and Survival II after Survival, so the values are looked up by name.
constexpr Level kLevels[] = {
    {names::kDifficultyEasy, "Easy"},         {names::kDifficultyNormal, "Normal"},
    {names::kDifficultyHard, "Hard"},         {names::kDifficultyHard2, "Hard II"},
    {names::kDifficultySurvival, "Survival"}, {names::kDifficultySurvival2, "Survival II"},
};

constexpr auto kLevelLabels = [] {
    std::array<std::string_view, std::size(kLevels)> labels{};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        labels[i] = kLevels[i].label;
    }
    return labels;
}();

// Game thread only.
UObject* ambient = nullptr;
// The manager our pause holds, or null.
UObject* pausedOn = nullptr;
// False when the game had the events paused itself before ours, so turning ours off leaves them paused.
bool gameRunsEvents = false;

sdk::ue::UFunction* AmbientFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendAmbientEventManager), function);
}

sdk::ue::UClass* Statics()
{
    return sdk::reflect::FindClass(names::kBendGameplayStatics);
}

sdk::ue::UFunction* StaticsFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(Statics(), function);
}

std::optional<bool> IsPaused(UObject* manager)
{
    sdk::call::Params params(AmbientFunction(names::kIsPaused));
    if (!sdk::call::Invoke(manager, params)) {
        return std::nullopt;
    }
    return params.GetBool(names::kReturnValue);
}

bool Release()
{
    if (!pausedOn || !sdk::engine::IsLive(pausedOn)) {
        pausedOn = nullptr;
        return true;
    }
    if (gameRunsEvents) {
        sdk::call::Params params(AmbientFunction(names::kUnpause));
        if (!sdk::call::Invoke(pausedOn, params)) {
            return false;
        }
        xt::log::Info("ambient events running again");
    }
    pausedOn = nullptr;
    return true;
}

std::optional<std::uint8_t> LevelValue(std::size_t index)
{
    const sdk::ue::UProperty* property =
        sdk::reflect::FindProperty(StaticsFunction(names::kSetGameDifficulty), names::kInGameDifficulty);
    return property ? sdk::reflect::EnumValue(sdk::ue::EnumOf(property), kLevels[index].entry) : std::nullopt;
}

}

const char* MissingQuietRoads()
{
    return AmbientFunction(names::kPause) && AmbientFunction(names::kUnpause) && AmbientFunction(names::kIsPaused)
               ? nullptr
               : "Needs BendAmbientEventManager.Pause, Unpause and IsPaused. Not found in this game build.";
}

const char* MissingDifficulty()
{
    if (!StaticsFunction(names::kSetGameDifficulty) || !StaticsFunction(names::kGetGameDifficulty)) {
        return "Needs BendGameplayStatics.SetGameDifficulty and GetGameDifficulty. Not found in this game build.";
    }
    for (std::size_t i = 0; i < std::size(kLevels); ++i) {
        if (!LevelValue(i)) {
            return "Needs the EGameDifficulty entries. Not found in this game build.";
        }
    }
    return nullptr;
}

std::span<const std::string_view> DifficultyLabels()
{
    return kLevelLabels;
}

bool SetQuietRoads(bool on)
{
    if (!on) {
        return Release();
    }
    UObject* manager = threats::Live(ambient, names::kBendAmbientEventManager);
    const auto paused = manager ? IsPaused(manager) : std::nullopt;
    if (!paused) {
        return false;
    }
    if (manager != pausedOn) {
        pausedOn = manager;
        gameRunsEvents = !*paused;
    }
    if (*paused) {
        return true;
    }
    // Not paused while ours is on means the game unpaused it, so it wants events again once ours is off.
    gameRunsEvents = true;
    sdk::call::Params params(AmbientFunction(names::kPause));
    if (!params.SetBool(names::kForceUnload, true) || !sdk::call::Invoke(manager, params)) {
        return false;
    }
    xt::log::Info("ambient events paused");
    return true;
}

std::optional<std::size_t> Difficulty()
{
    // With no controller the getter answers Normal, which is not the save's value.
    if (!session::PlayerController()) {
        return std::nullopt;
    }
    sdk::call::Params params(StaticsFunction(names::kGetGameDifficulty));
    if (!sdk::call::Invoke(sdk::reflect::DefaultObject(Statics()), params)) {
        return std::nullopt;
    }
    const auto value = params.GetByte(names::kReturnValue);
    for (std::size_t i = 0; value && i < std::size(kLevels); ++i) {
        if (LevelValue(i) == value) {
            return i;
        }
    }
    return std::nullopt;
}

bool SetDifficulty(std::size_t index)
{
    const auto value = index < std::size(kLevels) ? LevelValue(index) : std::nullopt;
    const auto before = Difficulty();
    sdk::call::Params params(StaticsFunction(names::kSetGameDifficulty));
    if (!value || !before || !params.SetByte(names::kInGameDifficulty, *value) ||
        !sdk::call::Invoke(sdk::reflect::DefaultObject(Statics()), params)) {
        return false;
    }
    xt::log::Info("difficulty {} to {}", kLevels[*before].label, kLevels[index].label);
    return true;
}

}
