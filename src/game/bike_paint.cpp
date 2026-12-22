#include "game/bike_paint.h"

#include "game/items_kit.h"
#include "game/tags.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <string_view>

namespace tdgm::game::bike_paint {
namespace {

namespace names = sdk::names;
using bike_parts_shop::Skin;
using sdk::ue::FName;
using sdk::ue::UObject;

// ApplyBikeSkin's SkinIndex, and the stored tag it writes. EquipDefaultParts sets the standard paint, standard base
// and no decal in this same order.
struct Slot {
    std::int32_t index;
    std::string_view stored;
};

std::optional<Slot> SlotOf(Skin skin)
{
    switch (skin) {
    case Skin::Paint:
        return Slot{0, names::kStoredSkinParts};
    case Skin::Frame:
        return Slot{1, names::kStoredSkinChassis};
    case Skin::Decal:
        return Slot{2, names::kStoredSkinTank};
    case Skin::None:
    case Skin::Other:
        break;
    }
    return std::nullopt;
}

}

const char* Missing()
{
    using items_kit::HasFunction;
    using items_kit::HasProperty;
    const bool found = HasFunction(names::kInventoryBikePartStorage, names::kUnlockSkin) &&
                       HasFunction(names::kInventoryBikePartStorage, names::kApplyBikeSkin) &&
                       HasProperty(names::kInventoryBikePartStorage, names::kUnlockedSkinTags) &&
                       HasProperty(names::kInventoryBikePartStorage, names::kStoredSkinParts) &&
                       HasProperty(names::kInventoryBikePartStorage, names::kStoredSkinChassis) &&
                       HasProperty(names::kInventoryBikePartStorage, names::kStoredSkinTank);
    return found ? nullptr
                 : "Needs InventoryBikePartStorage.UnlockSkin and ApplyBikeSkin. Not found in this game build.";
}

std::optional<std::vector<FName>> Unlocked(const UObject* storage)
{
    const auto list = sdk::reflect::ReadArray(storage, names::kUnlockedSkinTags);
    if (!list || !list->elementType) {
        return std::nullopt;
    }
    std::vector<FName> unlocked;
    for (std::int32_t i = 0; i < list->count; ++i) {
        if (const auto tag = tags::Read(list->At(i), list->elementType)) {
            unlocked.push_back(*tag);
        }
    }
    return unlocked;
}

std::optional<FName> Fitted(const UObject* storage, Skin skin)
{
    const auto slot = SlotOf(skin);
    const sdk::ue::UProperty* stored =
        slot ? sdk::reflect::FindProperty(sdk::ue::ClassOf(storage), slot->stored) : nullptr;
    if (!stored) {
        return std::nullopt;
    }
    return tags::Read(reinterpret_cast<const std::byte*>(storage) + sdk::ue::OffsetOf(stored),
                      sdk::ue::StructOf(stored));
}

bool Unlock(UObject* storage, FName tag)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kUnlockSkin));
    return tags::Set(params, names::kTag, tag) && sdk::call::Invoke(storage, params) &&
           params.GetBool(names::kReturnValue).value_or(false);
}

bool Apply(UObject* storage, FName tag, Skin skin)
{
    const auto slot = SlotOf(skin);
    if (!slot) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(storage), names::kApplyBikeSkin));
    return tags::Set(params, names::kSkinTag, tag) && params.SetInt(names::kSkinIndex, slot->index) &&
           sdk::call::Invoke(storage, params);
}

}
