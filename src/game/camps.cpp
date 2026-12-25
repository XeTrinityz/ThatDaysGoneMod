#include "game/camps.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace tdgm::game::camps {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

struct Camp {
    std::string_view entry;
    std::string_view label;
};

// A camp is found by its EAIFactionType entry. The values are read from the enum at run time.
constexpr Camp kCamps[] = {
    {names::kFactionCopeland, "Copeland's"},
    {names::kFactionHotsprings, "Hot Springs"},
    {names::kFactionIronMikes, "Lost Lake"},
    {names::kFactionDiamondLake, "Diamond Lake"},
    {names::kFactionWizardIsland, "Wizard Island"},
};

constexpr auto kLabels = [] {
    std::array<std::string_view, std::size(kCamps)> labels{};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        labels[i] = kCamps[i].label;
    }
    return labels;
}();

// Game thread only.
UObject* manager = nullptr;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

sdk::ue::UFunction* LookupFunction()
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kFactionManager),
                                      names::kGetEncampmentDataForFaction);
}

// The enum comes from the byte parameter of GetEncampmentDataForFaction.
std::optional<std::uint8_t> FactionValue(std::size_t index)
{
    const sdk::ue::UProperty* param = sdk::reflect::FindProperty(LookupFunction(), names::kType);
    return param ? sdk::reflect::EnumValue(sdk::ue::EnumOf(param), kCamps[index].entry) : std::nullopt;
}

UObject* Manager()
{
    if (!sdk::engine::IsLive(manager)) {
        manager = sdk::reflect::FindInstance(sdk::reflect::FindClass(names::kFactionManager));
        if (manager) {
            xt::log::Info("camps: faction manager {}", sdk::engine::ObjectName(manager));
        }
    }
    return manager;
}

UObject* FindCamp(UObject* factions, std::size_t index)
{
    const auto faction = FactionValue(index);
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(factions),
                                                        names::kGetEncampmentDataForFaction));
    if (!faction || !params.SetByte(names::kType, *faction) || !sdk::call::Invoke(factions, params)) {
        return nullptr;
    }
    return params.GetUObject(names::kReturnValue);
}

std::optional<std::int32_t> TrustOf(UObject* camp)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(camp), names::kGetTrust));
    return sdk::call::Invoke(camp, params) ? params.GetInt(names::kReturnValue) : std::nullopt;
}

void LogCamp(std::size_t index, std::string_view when, UObject* camp)
{
    xt::log::Info("camp {} {}: credits {}, trust {}", kCamps[index].label, when,
                    sdk::reflect::ReadInt(camp, names::kCredits).value_or(-1), TrustOf(camp).value_or(-1));
}

// The thresholds add up, so full trust is their sum. Config can change them, so they are read live.
std::optional<std::int32_t> FullTrust(UObject* factions)
{
    const auto low = sdk::reflect::ReadInt(factions, names::kTrustRequiredForLow);
    const auto medium = sdk::reflect::ReadInt(factions, names::kTrustRequiredForMedium);
    const auto high = sdk::reflect::ReadInt(factions, names::kTrustRequiredForHigh);
    const auto total = sdk::reflect::ReadInt(factions, names::kTrustTotal);
    const std::int32_t sum = low && medium && high ? *low + *medium + *high : 0;
    const std::int32_t full = std::max(total.value_or(0), sum);
    return full > 0 ? std::optional(full) : std::nullopt;
}

template <class Change>
Outcome Act(std::size_t index, Change change)
{
    if (index >= std::size(kCamps)) {
        return Outcome::NoCamp;
    }
    UObject* factions = Manager();
    if (!factions) {
        xt::log::Info("camps: no faction manager yet");
        return Outcome::NotLoaded;
    }
    UObject* camp = FindCamp(factions, index);
    if (!camp) {
        xt::log::Info("camp {} not found", kCamps[index].label);
        return Outcome::NoCamp;
    }
    LogCamp(index, "before", camp);
    const bool done = change(factions, camp);
    LogCamp(index, "after", camp);
    return done ? Outcome::Done : Outcome::Failed;
}

bool SetTrust(UObject* factions, UObject* camp)
{
    const auto full = FullTrust(factions);
    xt::log::Info("camps: full trust {}", full.value_or(-1));
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(camp), names::kSetTrust));
    return full && params.SetInt(names::kTrust, *full) && sdk::call::Invoke(camp, params);
}

}

const char* MissingCamps()
{
    if (!LookupFunction()) {
        return "Needs FactionManager.GetEncampmentDataForFaction. Not found in this game build.";
    }
    for (std::size_t i = 0; i < std::size(kCamps); ++i) {
        if (!FactionValue(i)) {
            return "Needs the EAIFactionType camp entries. Not found in this game build.";
        }
    }
    return nullptr;
}

const char* MissingCredits()
{
    if (const char* reason = MissingCamps()) {
        return reason;
    }
    return HasFunction(names::kBendEncampmentData, names::kGainCredits)
               ? nullptr
               : "Needs BendEncampmentData.GainCredits. Not found in this game build.";
}

const char* MissingTrust()
{
    if (const char* reason = MissingCamps()) {
        return reason;
    }
    return HasFunction(names::kBendEncampmentData, names::kModifyTrust)
               ? nullptr
               : "Needs BendEncampmentData.ModifyTrust. Not found in this game build.";
}

const char* MissingMaxTrust()
{
    if (const char* reason = MissingCamps()) {
        return reason;
    }
    if (!HasFunction(names::kBendEncampmentData, names::kSetTrust)) {
        return "Needs BendEncampmentData.SetTrust. Not found in this game build.";
    }
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kFactionManager), names::kTrustTotal)
               ? nullptr
               : "Needs FactionManager.TrustTotal. Not found in this game build.";
}

std::span<const std::string_view> Labels()
{
    return kLabels;
}

Outcome AddCredits(std::size_t camp, int credits)
{
    return Act(camp, [credits](UObject*, UObject* data) {
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(data), names::kGainCredits));
        return params.SetInt(names::kToGain, credits) && sdk::call::Invoke(data, params);
    });
}

Outcome AddTrust(std::size_t camp, int trust)
{
    bool moved = true;
    const Outcome outcome = Act(camp, [trust, &moved](UObject*, UObject* data) {
        const auto before = TrustOf(data);
        sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(data), names::kModifyTrust));
        // notify lets the HUD show a tier change.
        const bool called = params.SetInt(names::kModification, trust) && params.SetBool(names::kNotify, true) &&
                            sdk::call::Invoke(data, params);
        moved = !before || TrustOf(data) != before;
        return called;
    });
    return outcome == Outcome::Done && !moved ? Outcome::AtMax : outcome;
}

Outcome MaxTrust(std::size_t camp)
{
    return Act(camp, SetTrust);
}

std::optional<readout::Value> Credits(std::size_t camp)
{
    UObject* factions = camp < std::size(kCamps) ? Manager() : nullptr;
    UObject* data = factions ? FindCamp(factions, camp) : nullptr;
    const auto credits = data ? sdk::reflect::ReadInt(data, names::kCredits) : std::nullopt;
    if (!credits) {
        return std::nullopt;
    }
    return readout::Value{*credits, std::nullopt};
}

std::optional<readout::Value> Trust(std::size_t camp)
{
    UObject* factions = camp < std::size(kCamps) ? Manager() : nullptr;
    UObject* data = factions ? FindCamp(factions, camp) : nullptr;
    const auto trust = data ? TrustOf(data) : std::nullopt;
    if (!trust) {
        return std::nullopt;
    }
    const auto full = FullTrust(factions);
    return readout::Value{*trust, full ? std::optional<std::int64_t>(*full) : std::nullopt};
}

std::optional<readout::Value> AtFullTrust()
{
    UObject* factions = Manager();
    const auto full = factions ? FullTrust(factions) : std::nullopt;
    if (!full) {
        return std::nullopt;
    }
    bool found = false;
    std::int64_t atFull = 0;
    for (std::size_t i = 0; i < std::size(kCamps); ++i) {
        UObject* data = FindCamp(factions, i);
        const auto trust = data ? TrustOf(data) : std::nullopt;
        found = found || trust.has_value();
        if (trust && *trust >= *full) {
            ++atFull;
        }
    }
    if (!found) {
        return std::nullopt;
    }
    return readout::Value{atFull, static_cast<std::int64_t>(std::size(kCamps))};
}

Outcome MaxTrustEverywhere()
{
    Outcome result = Outcome::Done;
    for (std::size_t i = 0; i < std::size(kCamps); ++i) {
        const Outcome outcome = MaxTrust(i);
        if (outcome == Outcome::NotLoaded) {
            return outcome;
        }
        if (result == Outcome::Done) {
            result = outcome;
        }
    }
    return result;
}

}
