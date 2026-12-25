#include "game/progress_level.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <format>
#include <string_view>
#include <utility>

namespace tdgm::game::progress_level {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasProperty(std::string_view className, std::string_view property)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(className), property) != nullptr;
}

bool HasExperience()
{
    return HasFunction(names::kBendPlayerController, names::kGetAttributeManager) &&
           HasProperty(names::kCharacterAttributeManager, names::kPlayerExperienceLevel) &&
           HasFunction(names::kPlayerExperienceLevel, names::kGetLevel) &&
           HasFunction(names::kPlayerExperienceLevel, names::kGetMaxLevel) &&
           HasFunction(names::kPlayerExperienceLevel, names::kGetCurrentExperience);
}

// Game thread. Its AddXP and Debug_SetLevel forward to the player's PlayerExperienceLevel.
UObject* AttributeManager()
{
    return sdk::call::CallGetter(session::PlayerController(), names::kGetAttributeManager);
}

// Other PlayerExperienceLevel objects exist and read 0, so take the one the manager holds.
UObject* Experience(UObject* manager)
{
    return sdk::reflect::ReadObject(manager, names::kPlayerExperienceLevel);
}

std::optional<std::int32_t> CallInt(UObject* object, std::string_view function)
{
    if (!object) {
        return std::nullopt;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(object), function));
    return sdk::call::Invoke(object, params) ? params.GetInt(names::kReturnValue) : std::nullopt;
}

struct Levels {
    int level;
    int max;
};

std::optional<Levels> ReadLevels(UObject* experience)
{
    const auto level = CallInt(experience, names::kGetLevel);
    const auto max = CallInt(experience, names::kGetMaxLevel);
    return level && max ? std::optional(Levels{*level, *max}) : std::nullopt;
}

std::string_view StatName(Stat stat)
{
    switch (stat) {
    case Stat::Health:
        return names::kHealth;
    case Stat::Stamina:
        return names::kStamina;
    case Stat::Focus:
        break;
    }
    return names::kFocus;
}

// The player's BendAttribute for the stat. GetAttribute matches the FName the BendAttributeSet property carries.
UObject* Attribute(Stat stat)
{
    const sdk::ue::UProperty* property =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendAttributeSet), StatName(stat));
    UObject* system = sdk::reflect::ReadObject(session::Pawn(), names::kAbilitySystemComponent);
    if (!property || !system) {
        return nullptr;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(system), names::kGetAttribute));
    if (!params.SetName(names::kName, sdk::ue::NameOf(property)) || !sdk::call::Invoke(system, params)) {
        return nullptr;
    }
    return params.GetUObject(names::kReturnValue);
}

// EnemiesNearby reads as "enemies nearby".
std::string Words(std::string_view name)
{
    std::string text;
    for (std::size_t i = 0; i < name.size(); ++i) {
        const auto c = static_cast<unsigned char>(name[i]);
        if (c == '_') {
            text += ' ';
            continue;
        }
        if (std::isupper(c) && i > 0 && std::islower(static_cast<unsigned char>(name[i - 1]))) {
            text += ' ';
        }
        text += static_cast<char>(std::tolower(c));
    }
    return text;
}

// The name of the ReasonForFailing entry the game set, or its number when the enum cannot be read.
std::string Reason(const sdk::call::Params& params)
{
    const auto value = params.GetByte(names::kReasonForFailing);
    const sdk::ue::UProperty* property = sdk::reflect::FindProperty(params.Function(), names::kReasonForFailing);
    if (!value || !property) {
        return {};
    }
    const UObject* reasons = sdk::ue::EnumOf(property);
    const std::int32_t count = reasons ? sdk::ue::EnumCountOf(reasons) : 0;
    for (std::int32_t i = 0; i < count; ++i) {
        const sdk::ue::EnumEntry entry = sdk::ue::EnumEntryOf(reasons, i);
        if (entry.value != *value) {
            continue;
        }
        std::string name = sdk::engine::NameToString(entry.name);
        if (const std::size_t scope = name.rfind("::"); scope != std::string::npos) {
            name.erase(0, scope + 2);
        }
        return Words(name);
    }
    return std::format("reason {}", *value);
}

}

const char* MissingXp()
{
    return HasExperience() && HasFunction(names::kCharacterAttributeManager, names::kAddXP)
               ? nullptr
               : "Needs CharacterAttributeManager.AddXP. Not found in this game build.";
}

const char* MissingSetLevel()
{
    return HasExperience() && HasFunction(names::kCharacterAttributeManager, names::kDebugSetLevel)
               ? nullptr
               : "Needs CharacterAttributeManager.Debug_SetLevel. Not found in this game build.";
}

const char* MissingInjectors()
{
    const bool found = HasProperty(names::kBendPlayerPawn, names::kAbilitySystemComponent) &&
                       HasFunction(names::kBendAbilitySystemComponent, names::kGetAttribute) &&
                       HasFunction(names::kBendAttribute, names::kAdjustAttributeLevel) &&
                       HasProperty(names::kBendAttribute, names::kAttributeLevel) &&
                       HasProperty(names::kBendAttribute, names::kMaxAttributeLevel) &&
                       HasProperty(names::kBendAttributeSet, names::kHealth) &&
                       HasProperty(names::kBendAttributeSet, names::kStamina) &&
                       HasProperty(names::kBendAttributeSet, names::kFocus);
    return found ? nullptr : "Needs BendAttribute.AdjustAttributeLevel. Not found in this game build.";
}

const char* MissingSave()
{
    const bool found = HasFunction(names::kBendGameMode, names::kIsSafeForOWSave) &&
                       HasFunction(names::kBendGameplayStatics, names::kBendQuickSave);
    return found ? nullptr : "Needs BendGameplayStatics.BendQuickSave. Not found in this game build.";
}

std::optional<readout::Value> LevelAndMax()
{
    const auto levels = ReadLevels(Experience(AttributeManager()));
    return levels ? std::optional(readout::Value{levels->level, levels->max}) : std::nullopt;
}

std::optional<readout::Value> Injectors(Stat stat)
{
    UObject* attribute = Attribute(stat);
    const auto level = sdk::reflect::ReadInt(attribute, names::kAttributeLevel);
    const auto max = sdk::reflect::ReadInt(attribute, names::kMaxAttributeLevel);
    if (!level) {
        return std::nullopt;
    }
    return max && *max > 0 ? readout::Value{*level, *max} : readout::Value{*level};
}

Change AddXp(int amount)
{
    UObject* manager = AttributeManager();
    UObject* experience = Experience(manager);
    const auto levels = ReadLevels(experience);
    const auto before = CallInt(experience, names::kGetCurrentExperience);
    if (!levels || !before) {
        xt::log::Info("xp: no attribute manager yet");
        return {Outcome::NotLoaded};
    }
    // The game drops XP once the level is maxed.
    if (levels->level >= levels->max) {
        return {Outcome::AtMax, 0, levels->level};
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kAddXP));
    if (!params.SetInt(names::kXp, amount) || !sdk::call::Invoke(manager, params)) {
        return {Outcome::Failed};
    }
    const int after = CallInt(experience, names::kGetCurrentExperience).value_or(*before);
    const int level = CallInt(experience, names::kGetLevel).value_or(levels->level);
    xt::log::Info("xp: asked {}, added {}, level {} to {}", amount, after - *before, levels->level, level);
    return {Outcome::Done, after - *before, level};
}

Change SetLevel(int target)
{
    UObject* manager = AttributeManager();
    UObject* experience = Experience(manager);
    const auto levels = ReadLevels(experience);
    if (!levels) {
        xt::log::Info("level: no attribute manager yet");
        return {Outcome::NotLoaded};
    }
    if (levels->level >= levels->max) {
        return {Outcome::AtMax, 0, levels->level};
    }
    // Lowering would leave the skill points of the dropped levels behind, so only go up.
    target = std::min(target, levels->max);
    if (target <= levels->level) {
        return {Outcome::NotHigher, 0, levels->level};
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kDebugSetLevel));
    if (!params.SetInt(names::kNewLevel, target) || !sdk::call::Invoke(manager, params)) {
        return {Outcome::Failed};
    }
    const int level = CallInt(experience, names::kGetLevel).value_or(levels->level);
    xt::log::Info("level: {} to {}, asked {}, max {}", levels->level, level, target, levels->max);
    return {level > levels->level ? Outcome::Done : Outcome::Failed, 0, level};
}

Change MaxInjector(Stat stat)
{
    UObject* attribute = Attribute(stat);
    const auto level = sdk::reflect::ReadInt(attribute, names::kAttributeLevel);
    const auto max = sdk::reflect::ReadInt(attribute, names::kMaxAttributeLevel);
    if (!level || !max) {
        xt::log::Info("injectors {}: no attribute yet", StatName(stat));
        return {Outcome::NotLoaded};
    }
    if (*max <= 0) {
        xt::log::Warn("injectors {}: max level reads {}", StatName(stat), *max);
        return {Outcome::Failed};
    }
    if (*level >= *max) {
        return {Outcome::AtMax, 0, *level};
    }
    // The level is all an injector changes. The game then applies that level's stats from its own table.
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(attribute), names::kAdjustAttributeLevel));
    if (!params.SetInt(names::kValue, *max - *level) || !sdk::call::Invoke(attribute, params)) {
        return {Outcome::Failed};
    }
    const int after = sdk::reflect::ReadInt(attribute, names::kAttributeLevel).value_or(*level);
    xt::log::Info("injectors {}: level {} to {} of {}", StatName(stat), *level, after, *max);
    return {after > *level ? Outcome::Done : Outcome::Failed, 0, after};
}

Save SaveNow()
{
    UObject* gameMode = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kBendGameMode));
    UObject* statics = sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kBendGameplayStatics));
    if (!gameMode || !statics || !session::Pawn()) {
        xt::log::Info("save: not loaded yet");
        return {Outcome::NotLoaded};
    }
    // Zeroed parameters ask the same as the quick save does. A normal request, not critical, no bike or interact check.
    sdk::call::Params safe(sdk::reflect::FindFunction(sdk::ue::ClassOf(gameMode), names::kIsSafeForOWSave));
    if (!sdk::call::Invoke(gameMode, safe)) {
        return {Outcome::Failed};
    }
    if (!safe.GetBool(names::kReturnValue).value_or(false)) {
        std::string reason = Reason(safe);
        xt::log::Info("save: not safe, {}", reason.empty() ? "no reason" : reason);
        return {Outcome::NotSafe, std::move(reason)};
    }
    sdk::call::Params save(sdk::reflect::FindFunction(sdk::ue::ClassOf(statics), names::kBendQuickSave));
    if (!sdk::call::Invoke(statics, save)) {
        return {Outcome::Failed};
    }
    xt::log::Info("save: quick save started");
    return {Outcome::Done};
}

}
