#include "game/threats.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cstdint>
#include <string_view>
#include <vector>

namespace tdgm::game::threats {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Every roadside ambush and Marauder trap. The other ambient events, such as hordes and survivor rescues, still run.
constexpr std::string_view kAmbushEntries[] = {
    names::kAmbientAmbush,
    names::kAmbientAmbushBuilding,
    names::kAmbientAmbushCarCrash,
    names::kAmbientAmbushClothesline,
    names::kAmbientAmbushLootNewt,
    names::kAmbientAmbushMotorcycle,
    names::kAmbientAmbushMotorcycleInProgress,
    names::kAmbientAmbushPlayDead,
    names::kAmbientAmbushSnare,
    names::kAmbientAmbushSniper,
};

// Game thread only.
UObject* manager = nullptr;
// The manager our blacklist was set on, or null.
UObject* blockedOn = nullptr;

sdk::ue::UClass* ManagerClass()
{
    return sdk::reflect::FindClass(names::kBendAmbientEventManager);
}

sdk::ue::UFunction* ManagerFunction(std::string_view function)
{
    return sdk::reflect::FindFunction(ManagerClass(), function);
}

// The Blacklist parameter, when it is an array of enum bytes as checked in this build.
const sdk::ue::UProperty* BlacklistParam()
{
    const sdk::ue::UProperty* list =
        sdk::reflect::FindProperty(ManagerFunction(names::kBlacklistAmbientEvents), names::kBlacklist);
    if (!IsPropertyOf(list, names::kArrayProperty)) {
        return nullptr;
    }
    const sdk::ue::UProperty* inner = sdk::ue::InnerOf(list);
    return IsPropertyOf(inner, names::kByteProperty) && sdk::ue::EnumOf(inner) ? list : nullptr;
}

// Empty unless every ambush entry is found in the enum.
std::vector<std::uint8_t> AmbushValues()
{
    const sdk::ue::UProperty* list = BlacklistParam();
    if (!list) {
        return {};
    }
    const UObject* eventEnum = sdk::ue::EnumOf(sdk::ue::InnerOf(list));
    std::vector<std::uint8_t> values;
    for (std::string_view entry : kAmbushEntries) {
        const auto value = sdk::reflect::EnumValue(eventEnum, entry);
        if (!value) {
            return {};
        }
        values.push_back(*value);
    }
    return values;
}

UObject* Manager()
{
    return Live(manager, names::kBendAmbientEventManager);
}

bool Unblock()
{
    if (!blockedOn || !sdk::engine::IsLive(blockedOn)) {
        blockedOn = nullptr;
        return true;
    }
    // The game has no getter for its blacklist, so the list it had before cannot be saved. Reset empties it, which
    // is what it holds outside of missions that set their own.
    sdk::call::Params params(ManagerFunction(names::kResetBlacklistOfAmbientEvents));
    if (!sdk::call::Invoke(blockedOn, params)) {
        return false;
    }
    blockedOn = nullptr;
    xt::log::Info("ambushes allowed again");
    return true;
}

}

const char* MissingNoAmbushes()
{
    if (!ManagerFunction(names::kBlacklistAmbientEvents) || !ManagerFunction(names::kResetBlacklistOfAmbientEvents)) {
        return "Needs BendAmbientEventManager.BlacklistAmbientEvents and ResetBlacklistOfAmbientEvents. Not found in "
               "this game build.";
    }
    return AmbushValues().empty() ? "Needs the EAmbientEventClass ambush entries. Not found in this game build."
                                  : nullptr;
}

bool SetNoAmbushes(bool on)
{
    if (!on) {
        return Unblock();
    }
    UObject* current = Manager();
    if (!current) {
        return false;
    }
    // Set once per manager, so a list a mission sets later is left alone.
    if (current == blockedOn) {
        return true;
    }
    const std::vector<std::uint8_t> values = AmbushValues();
    sdk::call::Params params(ManagerFunction(names::kBlacklistAmbientEvents));
    if (values.empty() || !params.SetByteArray(names::kBlacklist, values) || !sdk::call::Invoke(current, params)) {
        return false;
    }
    blockedOn = current;
    xt::log::Info("ambushes blocked, {} event types", values.size());
    return true;
}

UObject* Live(UObject*& cached, std::string_view className)
{
    if (sdk::engine::IsLive(cached)) {
        return cached;
    }
    cached = nullptr;
    // FindInstance walks the object table, so it waits for a save to be loaded. A miss holds for half a second.
    if (!session::PlayerController()) {
        return nullptr;
    }
    cached = sdk::reflect::FindInstance(sdk::reflect::FindClass(className));
    if (cached) {
        xt::log::Info("threats: {} {}", className, sdk::engine::ObjectName(cached));
    }
    return cached;
}

bool IsPropertyOf(const sdk::ue::UProperty* property, std::string_view propertyClass)
{
    return property && sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(property)), propertyClass);
}

}
