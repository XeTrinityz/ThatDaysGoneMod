#include "game/bike_parts_own.h"

#include "game/items_kit.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <cstddef>
#include <cstdint>

namespace tdgm::game::bike_parts_own {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// EMotorcyclePartType has 37 slots. Larger counts mean a bad read.
constexpr std::int32_t kMaxSlots = 64;
constexpr std::int32_t kMaxOwnedInSlot = 256;

constexpr std::string_view kEquippedPart[] = {names::kPart};

std::optional<bool> CallWithPart(UObject* storage, std::string_view function, UObject* part, UObject* bike)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), function));
    if (!params.SetUObject(names::kItemPart, part) || (bike && !params.SetUObject(names::kVehicle, bike)) ||
        !sdk::call::Invoke(storage, params)) {
        return std::nullopt;
    }
    return params.GetBool(names::kReturnValue);
}

}

const char* Missing()
{
    using items_kit::HasFunction;
    using items_kit::HasProperty;
    const bool found = HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kBikePartStorage) &&
                       HasFunction(names::kInventoryBikePartStorage, names::kAddPartFromInventoryItem) &&
                       HasFunction(names::kInventoryBikePartStorage, names::kEquipPartFromInventoryItem) &&
                       HasFunction(names::kInventoryBikePartStorage, names::kEquipDefaultParts) &&
                       HasFunction(names::kInventoryBikePartStorage, names::kApplyToVehicle) &&
                       HasProperty(names::kInventoryBikePartStorage, names::kEquipSlots);
    return found ? nullptr
                 : "Needs InventoryBikePartStorage.EquipPartFromInventoryItem and EquipDefaultParts. Not found in "
                   "this game build.";
}

UObject* Storage()
{
    UObject* inventory = items_kit::Inventory();
    return inventory ? sdk::call::CallGetter(inventory, names::kBikePartStorage) : nullptr;
}

std::unordered_set<const UObject*> Owned(const UObject* storage)
{
    std::unordered_set<const UObject*> owned;
    if (!sdk::reflect::IsA(storage, sdk::reflect::FindClass(names::kInventoryBikePartStorage))) {
        return owned;
    }
    const auto* lists = sdk::ue::Read<const std::byte*>(storage, sdk::offsets::kOwnedPartLists);
    const auto slots = sdk::ue::Read<std::int32_t>(storage, sdk::offsets::kOwnedPartLists + sizeof(void*));
    if (!lists || slots <= 0 || slots > kMaxSlots) {
        return owned;
    }
    for (std::int32_t slot = 0; slot < slots; ++slot) {
        const std::byte* list = lists + static_cast<std::size_t>(slot) * sdk::offsets::kOwnedPartListSize;
        const auto* parts = sdk::ue::Read<const std::byte*>(list, sdk::offsets::kOwnedPartListParts);
        const auto count = sdk::ue::Read<std::int32_t>(list, sdk::offsets::kOwnedPartListParts + sizeof(void*));
        if (!parts || count <= 0 || count > kMaxOwnedInSlot) {
            continue;
        }
        for (std::int32_t i = 0; i < count; ++i) {
            const std::byte* part = parts + static_cast<std::size_t>(i) * sdk::offsets::kOwnedPartSize;
            const auto* item = sdk::ue::Read<const UObject*>(part, sdk::offsets::kStorageItemObject);
            if (sdk::engine::IsLive(item)) {
                owned.insert(item);
            }
        }
    }
    return owned;
}

std::unordered_set<const UObject*> Fitted(const UObject* storage)
{
    std::unordered_set<const UObject*> fitted;
    const auto slots = sdk::reflect::ReadArray(storage, names::kEquipSlots);
    const auto partAt = slots && slots->elementType
                            ? sdk::reflect::PathOffset(slots->elementType, kEquippedPart, names::kStructProperty)
                            : std::nullopt;
    if (!partAt) {
        return fitted;
    }
    for (std::int32_t i = 0; i < slots->count; ++i) {
        const auto* item = sdk::ue::Read<const UObject*>(slots->At(i), *partAt + sdk::offsets::kStorageItemObject);
        if (sdk::engine::IsLive(item)) {
            fitted.insert(item);
        }
    }
    return fitted;
}

bool Add(UObject* storage, UObject* item)
{
    return CallWithPart(storage, names::kAddPartFromInventoryItem, item, nullptr).value_or(false);
}

bool Equip(UObject* storage, UObject* item, UObject* bike)
{
    return CallWithPart(storage, names::kEquipPartFromInventoryItem, item, bike).value_or(false);
}

bool EquipDefaults(UObject* storage, UObject* bike)
{
    sdk::call::Params defaults(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kEquipDefaultParts));
    if (!sdk::call::Invoke(storage, defaults)) {
        return false;
    }
    sdk::call::Params apply(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kApplyToVehicle));
    return apply.SetUObject(names::kVehicle, bike) && sdk::call::Invoke(storage, apply);
}

}
