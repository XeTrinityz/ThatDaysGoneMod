#include "game/bike_accents.h"

#include "game/bike_paint.h"
#include "game/bike_parts_own.h"
#include "game/bike_parts_shop.h"
#include "game/items_kit.h"
#include "game/tags.h"
#include "game/text.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"
#include "xt/core/log.h"

#include <algorithm>
#include <optional>
#include <tuple>

namespace tdgm::game::bike_accents {
namespace {

namespace names = sdk::names;
using bike_parts_shop::Skin;
using sdk::ue::FName;
using sdk::ue::UClass;
using sdk::ue::UObject;

struct Accent {
    FName tag;
    std::string key;
    std::string label;
    Skin slot = Skin::Decal;
};

std::vector<Accent> cached;
const UObject* cachedFor = nullptr;

bool Same(FName a, FName b)
{
    return a.index == b.index && a.number == b.number;
}

const char* HeadingOf(Skin slot)
{
    return slot == Skin::Decal ? "Custom Accents" : "Frame Paint";
}

std::string LabelOf(const UObject* item, std::string_view key)
{
    const sdk::ue::UProperty* name = sdk::reflect::FindProperty(sdk::ue::ClassOf(item), names::kDisplayName);
    std::string label =
        name && !text::Missing() ? text::Read(reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(name)) : "";
    while (!label.empty() && label.back() == ' ') {
        label.pop_back();
    }
    return label.empty() ? std::string(key.substr(key.rfind('.') + 1)) : label;
}

// The part items live for as long as the item manager does, so the object table is walked once per manager.
const std::vector<Accent>* Accents()
{
    const UObject* manager = items_kit::ItemManager();
    const auto* stock = bike_parts_shop::Parts();
    const UClass* partClass = sdk::reflect::FindClass(names::kInventoryItemMotorcyclePart);
    if (!manager || !stock || !partClass) {
        return nullptr;
    }
    if (manager == cachedFor) {
        return &cached;
    }
    std::vector<Accent> accents;
    for (std::int32_t i = 0; i < sdk::engine::ObjectCount(); ++i) {
        const UObject* item = sdk::engine::ObjectAt(i);
        if (!item || !sdk::reflect::IsA(item, partClass)) {
            continue;
        }
        Skin slot = Skin::Decal;
        auto tag = items_kit::TagWith(item, names::kSkinTankPrefix);
        if (!tag) {
            slot = Skin::Frame;
            tag = items_kit::TagWith(item, names::kSkinBasePrefix);
        }
        if (!tag) {
            continue;
        }
        std::string key = sdk::engine::NameToString(*tag);
        const bool known = std::ranges::find(accents, key, &Accent::key) != accents.end() ||
                           std::ranges::find(*stock, key, &bike_parts_shop::Part::key) != stock->end();
        if (!known) {
            std::string label = LabelOf(item, key);
            accents.push_back({*tag, std::move(key), std::move(label), slot});
        }
    }
    std::ranges::sort(accents, [](const Accent& a, const Accent& b) {
        // Accents first, then the frame paints.
        const bool frameA = a.slot != Skin::Decal;
        const bool frameB = b.slot != Skin::Decal;
        return std::tie(frameA, a.label) < std::tie(frameB, b.label);
    });
    xt::log::Info("bike accents: {} found", accents.size());
    cachedFor = manager;
    cached = std::move(accents);
    return &cached;
}

// The game repaints the bike from an equipped challenge skin each time it loads, which would cover the accent.
void ClearChallengeSkin()
{
    UClass* type = sdk::reflect::FindClass(names::kDLCGameplayStatics);
    UObject* statics = type ? sdk::reflect::DefaultObject(type) : nullptr;
    const auto stock = sdk::engine::FindName(names::kDlcBikeDefault);
    sdk::call::Params worn(sdk::reflect::FindFunction(type, names::kGetEquippedBikeSkinBP));
    if (!statics || !stock || !sdk::call::Invoke(statics, worn)) {
        return;
    }
    const auto* value =
        sdk::reflect::FindProperty(reinterpret_cast<sdk::ue::UStruct*>(worn.Function()), names::kReturnValue);
    const auto now = value ? tags::Read(static_cast<const std::byte*>(worn.Data()) + sdk::ue::OffsetOf(value),
                                        sdk::ue::StructOf(value))
                           : std::nullopt;
    if (!now || now->index == 0 || Same(*now, *stock)) {
        return;
    }
    sdk::call::Params equip(sdk::reflect::FindFunction(type, names::kEquipBikeSkinBP));
    const bool cleared = tags::Set(equip, names::kKey, *stock) && sdk::call::Invoke(statics, equip);
    xt::log::Info("bike accents: challenge skin {} cleared {}", sdk::engine::NameToString(*now), cleared);
}

}

const char* Missing()
{
    if (const char* why = bike_paint::Missing()) {
        return why;
    }
    return items_kit::HasItemTags() ? nullptr : "Needs InventoryItem.ItemTagContainer. Not found in this game build.";
}

std::vector<Row> Rows()
{
    std::vector<Row> rows;
    const auto* accents = Accents();
    const UObject* storage = accents ? bike_parts_own::Storage() : nullptr;
    if (!storage) {
        return rows;
    }
    const auto unlocked = bike_paint::Unlocked(storage).value_or(std::vector<FName>{});
    const auto tank = bike_paint::Fitted(storage, Skin::Decal);
    const auto frame = bike_paint::Fitted(storage, Skin::Frame);
    for (const Accent& accent : *accents) {
        const auto& fitted = accent.slot == Skin::Decal ? tank : frame;
        const bool owned = std::ranges::any_of(unlocked, [&](FName tag) { return Same(tag, accent.tag); });
        const char* state = fitted && Same(*fitted, accent.tag) ? "Fitted" : owned ? "Owned" : "Locked";
        rows.push_back({accent.key, accent.label, HeadingOf(accent.slot), state});
    }
    return rows;
}

std::vector<FName> Tags()
{
    std::vector<FName> tags;
    if (const auto* accents = Accents()) {
        for (const Accent& accent : *accents) {
            tags.push_back(accent.tag);
        }
    }
    return tags;
}

const char* Fit(std::string_view key)
{
    const auto* accents = Accents();
    UObject* storage = accents ? bike_parts_own::Storage() : nullptr;
    if (!storage) {
        return "Not loaded yet.";
    }
    const auto accent = std::ranges::find(*accents, key, &Accent::key);
    if (accent == accents->end()) {
        return "It's gone.";
    }
    const bool added = bike_paint::Unlock(storage, accent->tag);
    const bool applied = bike_paint::Apply(storage, accent->tag, accent->slot);
    xt::log::Info("bike accent: {} newly unlocked {}, applied {}", key, added, applied);
    if (!applied) {
        return "The game refused it.";
    }
    ClearChallengeSkin();
    return nullptr;
}

}
