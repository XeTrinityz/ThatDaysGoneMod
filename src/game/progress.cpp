#include "game/progress.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tdgm::game::progress {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// More than any carry limit. The game adds only up to the limit and returns what it added.
constexpr int kFillScrap = 999;

// More than the whole skill tree costs. The player's own points are put back once the skills are bought.
constexpr std::int32_t kSkillBudget = 1000000;

// Skill and recipe IDs are bytes. ID 0 is the empty entry, so the game starts at 1.
constexpr int kIdCount = 256;
constexpr int kFirstId = 1;

// Game thread only.
UObject* skillManager = nullptr;

UObject* SkillManager()
{
    if (!sdk::engine::IsLive(skillManager)) {
        skillManager = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kBendSkillManager));
    }
    return skillManager;
}

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool HasProperty(std::string_view className, std::string_view property)
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(className), property) != nullptr;
}

// The ESkillStatus value of an entry. The enum comes from the return value of SkillStatus.
std::optional<std::uint8_t> StatusValue(std::string_view entry)
{
    const sdk::ue::UProperty* result = sdk::reflect::FindProperty(
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendSkillManager), names::kSkillStatus),
        names::kReturnValue);
    return result ? sdk::reflect::EnumValue(sdk::ue::EnumOf(result), entry) : std::nullopt;
}

std::optional<std::uint8_t> Status(UObject* manager, std::uint8_t skill)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kSkillStatus));
    if (!params.SetByte(names::kSkillID, skill) || !sdk::call::Invoke(manager, params)) {
        return std::nullopt;
    }
    return params.GetByte(names::kReturnValue);
}

// The menu's own purchase. It needs the skill unlocked and enough points, spends them and fires the purchase events.
bool Purchase(UObject* manager, std::uint8_t skill)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kPurchaseSkill));
    return params.SetByte(names::kSkillID, skill) && sdk::call::Invoke(manager, params) &&
           params.GetBool(names::kReturnValue).value_or(false);
}

int CountStatus(UObject* manager, int count, std::uint8_t status)
{
    int matches = 0;
    for (int id = kFirstId; id < count; ++id) {
        if (Status(manager, static_cast<std::uint8_t>(id)) == status) {
            ++matches;
        }
    }
    return matches;
}

UObject* RecipeStorage()
{
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    return inventory ? sdk::call::CallGetter(inventory, names::kRecipeStorage) : nullptr;
}

int CountHiddenRecipes(UObject* storage, int count)
{
    int hidden = 0;
    for (int id = kFirstId; id < count; ++id) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kIsRecipeDiscovered));
        if (params.SetByte(names::kRecipeID, static_cast<std::uint8_t>(id)) && sdk::call::Invoke(storage, params) &&
            !params.GetBool(names::kReturnValue).value_or(true)) {
            ++hidden;
        }
    }
    return hidden;
}

}

const char* MissingSkillPoints()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendSkillManager), names::kAwardSkillPoints)
               ? nullptr
               : "Needs BendSkillManager.AwardSkillPoints. Not found in this game build.";
}

const char* MissingScrap()
{
    const bool found = sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendPlayerController),
                                                  names::kGetInventoryComponent) &&
                       sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kPlayerInventoryComponent),
                                                  names::kAdjustScrapCount);
    return found ? nullptr : "Needs PlayerInventoryComponent.AdjustScrapCount. Not found in this game build.";
}

const char* MissingLearnSkills()
{
    if (!HasFunction(names::kBendSkillManager, names::kPurchaseSkill)) {
        return "Needs BendSkillManager.PurchaseSkill. Not found in this game build.";
    }
    if (!HasProperty(names::kBendSkillManager, names::kSkills) ||
        !HasProperty(names::kBendSkillManager, names::kSkillPoints)) {
        return "Needs BendSkillManager.Skills and SkillPoints. Not found in this game build.";
    }
    return StatusValue(names::kSkillLocked) && StatusValue(names::kSkillUnlocked)
               ? nullptr
               : "Needs BendSkillManager.SkillStatus. Not found in this game build.";
}

const char* MissingRecipes()
{
    const bool found = HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kRecipeStorage) &&
                       HasFunction(names::kInventoryRecipeStorage, names::kIsRecipeDiscovered) &&
                       HasFunction(names::kInventoryRecipeStorage, names::kDebugDiscoverAllRecipes) &&
                       HasProperty(names::kInventoryRecipeStorage, names::kRecipeItems);
    return found ? nullptr : "Needs InventoryRecipeStorage.Debug_DiscoverAllRecipes. Not found in this game build.";
}

bool AddSkillPoints(int points)
{
    UObject* manager = SkillManager();
    if (!manager) {
        xt::log::Info("skill points: no skill manager yet");
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kAwardSkillPoints));
    if (!params.SetInt(names::kNumPoints, points) || !sdk::call::Invoke(manager, params)) {
        return false;
    }
    xt::log::Info("skill points +{}", points);
    return true;
}

bool FillScrap()
{
    const int scrap = kFillScrap;
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    if (!inventory) {
        xt::log::Info("scrap: no inventory yet");
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kAdjustScrapCount));
    if (!params.SetInt(names::kCount, scrap) || !sdk::call::Invoke(inventory, params)) {
        return false;
    }
    sdk::call::Params count(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kGetScrapCount));
    const auto total = sdk::call::Invoke(inventory, count) ? count.GetInt(names::kReturnValue) : std::nullopt;
    xt::log::Info("scrap filled, {} added, {} now", params.GetInt(names::kReturnValue).value_or(-1),
                    total.value_or(-1));
    return true;
}

std::optional<int> EmptyScrap()
{
    const auto before = Scrap();
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    if (!inventory || !before) {
        xt::log::Info("empty scrap: no inventory yet");
        return std::nullopt;
    }
    if (before->value <= 0) {
        return 0;
    }
    // A negative count takes the game's remove path. RemoveScrapCount does the same.
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kAdjustScrapCount));
    if (!params.SetInt(names::kCount, static_cast<std::int32_t>(-before->value)) ||
        !sdk::call::Invoke(inventory, params)) {
        return std::nullopt;
    }
    const auto after = Scrap();
    const std::int64_t left = after ? after->value : before->value;
    xt::log::Info("empty scrap: {} -> {}", before->value, left);
    return static_cast<int>(before->value - left);
}

std::optional<readout::Value> SkillPoints()
{
    UObject* manager = SkillManager();
    const auto points = manager ? sdk::reflect::ReadInt(manager, names::kSkillPoints) : std::nullopt;
    return points ? std::optional(readout::Value{*points, std::nullopt}) : std::nullopt;
}

std::optional<readout::Value> Scrap()
{
    UObject* inventory = sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
    if (!inventory) {
        return std::nullopt;
    }
    sdk::call::Params count(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kGetScrapCount));
    const auto total = sdk::call::Invoke(inventory, count) ? count.GetInt(names::kReturnValue) : std::nullopt;
    return total ? std::optional(readout::Value{*total, std::nullopt}) : std::nullopt;
}

Change LearnAllSkills()
{
    UObject* manager = SkillManager();
    const auto skills = manager ? sdk::reflect::ReadArray(manager, names::kSkills) : std::nullopt;
    const auto points = manager ? sdk::reflect::ReadInt(manager, names::kSkillPoints) : std::nullopt;
    if (!skills || !points) {
        xt::log::Info("skills: no skill manager yet");
        return {Outcome::NotLoaded};
    }
    const auto locked = StatusValue(names::kSkillLocked);
    const auto unlocked = StatusValue(names::kSkillUnlocked);
    if (!locked || !unlocked) {
        return {Outcome::Failed};
    }
    const int count = std::min(skills->count, kIdCount);
    int learned = 0;
    // A purchase can unlock more skills, such as the next tier, so go round until a pass buys nothing.
    for (bool bought = true; bought;) {
        bought = false;
        for (int id = kFirstId; id < count; ++id) {
            const auto skill = static_cast<std::uint8_t>(id);
            if (Status(manager, skill) != unlocked) {
                continue;
            }
            // Points are topped up for one purchase at a time, so a fault cannot leave the player rich.
            if (!sdk::reflect::WriteInt(manager, names::kSkillPoints, kSkillBudget)) {
                return {Outcome::Failed, learned};
            }
            const bool ok = Purchase(manager, skill);
            sdk::reflect::WriteInt(manager, names::kSkillPoints, *points);
            if (ok) {
                ++learned;
                bought = true;
            }
        }
    }
    const bool restored = sdk::reflect::WriteInt(manager, names::kSkillPoints, *points);
    const int stillLocked = CountStatus(manager, count, *locked);
    xt::log::Info("skills: learned {}, {} still locked, {} points kept{}", learned, stillLocked, *points,
                    restored ? "" : ", points not put back");
    if (learned > 0) {
        return {Outcome::Done, learned};
    }
    return {stillLocked > 0 ? Outcome::Locked : Outcome::Nothing};
}

Change UnlockAllRecipes()
{
    UObject* storage = RecipeStorage();
    const auto recipes = storage ? sdk::reflect::ReadArray(storage, names::kRecipeItems) : std::nullopt;
    if (!recipes) {
        xt::log::Info("recipes: no recipe storage yet");
        return {Outcome::NotLoaded};
    }
    const int count = std::min(recipes->count, kIdCount);
    const int before = CountHiddenRecipes(storage, count);
    if (before == 0) {
        return {Outcome::Nothing};
    }
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kDebugDiscoverAllRecipes));
    if (!sdk::call::Invoke(storage, params)) {
        return {Outcome::Failed};
    }
    const int after = CountHiddenRecipes(storage, count);
    xt::log::Info("recipes: unlocked {} of {}, {} still hidden", before - after, count - kFirstId, after);
    return {Outcome::Done, before - after};
}

}
