#include "game/bike_parts_shop.h"

#include "xt/core/log.h"
#include "game/completion.h"
#include "game/items_kit.h"
#include "game/tags.h"
#include "game/text.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <climits>
#include <cstddef>
#include <set>
#include <string_view>
#include <tuple>
#include <unordered_map>

namespace tdgm::game::bike_parts_shop {
namespace {

namespace names = sdk::names;
using sdk::ue::FName;
using sdk::ue::UObject;

// Regions is a fixed array of eight, as in discover.
constexpr std::int32_t kRegionCount = 8;
// A larger count means a bad read. A mechanic sells a handful per slot.
constexpr std::int32_t kMaxListed = 256;

constexpr std::string_view kTierPath[] = {names::kDetails, names::kTrustTier};

// Read once per loaded save. The mechanics' stock and the item manager do not change while it is loaded.
const UObject* cachedFor = nullptr;
std::vector<Part> cached;

struct Stock {
    const std::byte* lists = nullptr;
    sdk::ue::UStruct* type = nullptr;
};

// The stock item layout: a GameplayTag and the trust tier in its Details.
struct Layout {
    std::size_t tagAt = 0;
    sdk::ue::UStruct* tagType = nullptr;
    std::size_t tierAt = 0;
};

bool IsArray(const sdk::ue::UField* field)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), names::kArrayProperty);
}

std::optional<Layout> LayoutOf(sdk::ue::UStruct* element)
{
    const sdk::ue::UProperty* tag = element ? sdk::reflect::FindProperty(element, names::kTag) : nullptr;
    const auto tier = element ? sdk::reflect::PathOffset(element, kTierPath, names::kByteProperty) : std::nullopt;
    if (!tag || !tier) {
        return std::nullopt;
    }
    return Layout{static_cast<std::size_t>(sdk::ue::OffsetOf(tag)), sdk::ue::StructOf(tag), *tier};
}

// "FrontForks" reads "Front Forks".
std::string Spaced(std::string_view name)
{
    std::string out;
    for (std::size_t i = 0; i < name.size(); ++i) {
        if (i > 0 && std::isupper(static_cast<unsigned char>(name[i])) &&
            std::islower(static_cast<unsigned char>(name[i - 1]))) {
            out += ' ';
        }
        out += name[i];
    }
    return out;
}

std::int32_t RomanOf(std::string_view word)
{
    std::int32_t total = 0;
    std::int32_t last = 0;
    for (auto at = word.rbegin(); at != word.rend(); ++at) {
        const std::int32_t value = *at == 'I' ? 1 : *at == 'V' ? 5 : *at == 'X' ? 10 : 0;
        if (value == 0) {
            return -1;
        }
        total += value < last ? -value : value;
        last = std::max(last, value);
    }
    return word.empty() ? -1 : total;
}

// The last word of the tag or name, read as a number or a roman numeral.
std::int32_t NumberOf(std::string_view tag, std::string_view label)
{
    const std::string_view fromTag = tag.substr(tag.rfind('.') + 1);
    std::int32_t number = -1;
    const auto [end, error] = std::from_chars(fromTag.data(), fromTag.data() + fromTag.size(), number);
    if (error == std::errc() && end == fromTag.data() + fromTag.size()) {
        return number;
    }
    const auto space = label.rfind(' ');
    return space == std::string_view::npos ? -1 : RomanOf(label.substr(space + 1));
}

Skin SkinOf(std::string_view tag)
{
    if (tag.starts_with(names::kSkinPaintPrefix)) {
        return Skin::Paint;
    }
    if (tag.starts_with(names::kSkinBasePrefix)) {
        return Skin::Frame;
    }
    if (tag.starts_with(names::kSkinDecalPrefix)) {
        return Skin::Decal;
    }
    return Skin::Other;
}

std::int8_t FinishOf(std::string_view tag)
{
    if (!tag.starts_with(names::kSkinPaintPrefix)) {
        return -1;
    }
    const std::string_view rest = tag.substr(names::kSkinPaintPrefix.size());
    const auto dot = rest.find('.');
    const auto finish = dot == std::string_view::npos ? std::end(names::kSkinFinishes)
                                                      : std::ranges::find(names::kSkinFinishes, rest.substr(0, dot));
    return finish == std::end(names::kSkinFinishes) ? std::int8_t{-1}
                                                    : static_cast<std::int8_t>(finish - names::kSkinFinishes);
}

std::string HeadingOf(Skin skin, std::string_view slot)
{
    switch (skin) {
    case Skin::None:
        return Spaced(slot);
    case Skin::Paint:
        return "Paint";
    case Skin::Frame:
        return "Frame Paint";
    case Skin::Decal:
        return "Tank Decals";
    case Skin::Other:
        break;
    }
    return "Other Paint";
}

UObject* PartByTag(UObject* manager, FName tag)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(manager), names::kBikePartByTag));
    if (!tags::Set(params, names::kTag, tag) || !sdk::call::Invoke(manager, params)) {
        return nullptr;
    }
    UObject* part = params.GetUObject(names::kReturnValue);
    const sdk::ue::UClass* partClass = sdk::reflect::FindClass(names::kInventoryItemMotorcyclePart);
    return sdk::engine::IsLive(part) && sdk::reflect::IsA(part, partClass) ? part : nullptr;
}

std::string LabelOf(const UObject* item, std::string_view key)
{
    const sdk::ue::UProperty* name =
        item ? sdk::reflect::FindProperty(sdk::ue::ClassOf(item), names::kDisplayName) : nullptr;
    std::string label =
        name && !text::Missing() ? text::Read(reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(name)) : "";
    if (label.empty()) {
        const auto dot = key.rfind('.');
        label = std::string(dot == std::string_view::npos ? key : key.substr(dot + 1));
    }
    return label;
}

// Every camp's mechanic stock. Camps without a mechanic have none.
std::vector<Stock> StockLists(const UObject* data)
{
    std::vector<Stock> stock;
    sdk::ue::UClass* type = sdk::ue::ClassOf(data);
    const sdk::ue::UProperty* field = sdk::reflect::FindProperty(type, names::kRegions);
    const std::int32_t at = field ? sdk::ue::OffsetOf(field) : -1;
    const std::int32_t stride = field ? sdk::ue::ElementSizeOf(field) : 0;
    if (at < 0 || stride <= 0 || at + kRegionCount * stride > sdk::ue::PropertiesSizeOf(type)) {
        return stock;
    }
    std::set<const UObject*> seen;
    for (std::int32_t region = 0; region < kRegionCount; ++region) {
        const std::byte* base = reinterpret_cast<const std::byte*>(data) + at + region * stride;
        const auto camps = sdk::reflect::ReadArray(base, sdk::ue::StructOf(field), names::kEncampments);
        if (!camps || !camps->holdsObjects || camps->count > kMaxListed) {
            continue;
        }
        for (std::int32_t i = 0; i < camps->count; ++i) {
            const UObject* camp = camps->ObjectAt(i);
            const UObject* mechanic =
                sdk::engine::IsLive(camp) ? sdk::reflect::ReadObject(camp, names::kMechanicDataAsset) : nullptr;
            if (!sdk::engine::IsLive(mechanic) || !seen.insert(mechanic).second) {
                continue;
            }
            const sdk::ue::UProperty* lists =
                sdk::reflect::FindProperty(sdk::ue::ClassOf(mechanic), names::kBikeParts);
            if (lists) {
                stock.push_back({reinterpret_cast<const std::byte*>(mechanic) + sdk::ue::OffsetOf(lists),
                                 sdk::ue::StructOf(lists)});
            }
        }
    }
    return stock;
}

void ReadStock(const Stock& stock, UObject* manager, std::unordered_map<std::string, std::size_t>& index,
               std::vector<Part>& parts)
{
    std::int32_t slot = 0;
    for (const sdk::ue::UField* field = sdk::ue::ChildrenOf(stock.type); field;
         field = sdk::ue::NextOf(field), ++slot) {
        if (!IsArray(field)) {
            continue;
        }
        const std::string slotName = sdk::engine::NameToString(sdk::ue::NameOf(field));
        const auto list = sdk::reflect::ReadArray(stock.lists, stock.type, slotName);
        const auto layout = list ? LayoutOf(list->elementType) : std::nullopt;
        if (!layout || list->count > kMaxListed) {
            continue;
        }
        const bool theme = slotName == names::kTheme;
        for (std::int32_t i = 0; i < list->count; ++i) {
            const std::byte* entry = list->At(i);
            const auto tag = tags::Read(entry + layout->tagAt, layout->tagType);
            if (!tag || tag->index == 0) {
                continue;
            }
            const auto tier = sdk::ue::Read<std::uint8_t>(entry, layout->tierAt);
            std::string key = sdk::engine::NameToString(*tag);
            if (const auto known = index.find(key); known != index.end()) {
                parts[known->second].tier = std::min(parts[known->second].tier, tier);
                continue;
            }
            UObject* item = PartByTag(manager, *tag);
            // A part needs its item to be fitted. A paint is unlocked by its tag alone.
            if (!item && !theme) {
                xt::log::Info("bike shop: {} has no item", key);
                continue;
            }
            Part part;
            part.tag = *tag;
            part.skin = theme ? SkinOf(key) : Skin::None;
            part.finish = theme ? FinishOf(key) : std::int8_t{-1};
            part.label = LabelOf(item, key);
            part.heading = HeadingOf(part.skin, slotName);
            part.number = NumberOf(key, part.label);
            part.item = item;
            part.slot = slot;
            part.tier = tier;
            part.price = item ? sdk::reflect::ReadInt(item, names::kBaseValue).value_or(0) : 0;
            part.key = std::move(key);
            index.emplace(part.key, parts.size());
            parts.push_back(std::move(part));
        }
    }
}

void MarkStatSlots(std::vector<Part>& parts)
{
    std::set<std::int32_t> withStats;
    for (const Part& part : parts) {
        const auto stats = part.item && part.skin == Skin::None ? sdk::reflect::ReadArray(part.item, names::kStats)
                                                                 : std::nullopt;
        if (stats && stats->count > 0) {
            withStats.insert(part.slot);
        }
    }
    for (Part& part : parts) {
        part.slotHasStats = withStats.contains(part.slot);
    }
}

}

const char* Missing()
{
    using items_kit::HasFunction;
    using items_kit::HasProperty;
    const std::string_view encampments[] = {names::kRegions, names::kEncampments};
    const bool found = sdk::reflect::PathOffset(sdk::reflect::FindClass(names::kBendRegionsData), encampments,
                                                names::kArrayProperty) &&
                       HasProperty(names::kBendEncampmentData, names::kMechanicDataAsset) &&
                       HasProperty(names::kMerchantInventory, names::kBikeParts) &&
                       HasFunction(names::kInventoryItemManager, names::kGetInventoryItemManager) &&
                       HasFunction(names::kInventoryItemManager, names::kBikePartByTag) &&
                       HasProperty(names::kInventoryItem, names::kBaseValue) &&
                       HasProperty(names::kInventoryItemMotorcyclePart, names::kStats);
    if (!found) {
        return "Needs the camp mechanics' stock and InventoryItemManager.BikePartByTag. Not found in this game build.";
    }
    // The stock item struct is only reachable through a stock list.
    const sdk::ue::UProperty* lists =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kMerchantInventory), names::kBikeParts);
    const sdk::ue::UProperty* theme = sdk::reflect::FindProperty(sdk::ue::StructOf(lists), names::kTheme);
    const sdk::ue::UProperty* inner = theme && IsArray(theme) ? sdk::ue::InnerOf(theme) : nullptr;
    if (!inner || !LayoutOf(sdk::ue::StructOf(inner))) {
        return "Needs MerchantStockItem.Tag and Details.TrustTier. Not found in this game build.";
    }
    return nullptr;
}

const std::vector<Part>* Parts()
{
    UObject* mode = completion::GameMode();
    const UObject* data = mode ? sdk::reflect::ReadObject(mode, names::kRegionsData) : nullptr;
    if (!sdk::engine::IsLive(data)) {
        return nullptr;
    }
    if (data == cachedFor) {
        return &cached;
    }
    UObject* manager = items_kit::ItemManager();
    if (!manager) {
        return nullptr;
    }
    const std::vector<Stock> stock = StockLists(data);
    std::vector<Part> parts;
    std::unordered_map<std::string, std::size_t> index;
    for (const Stock& lists : stock) {
        ReadStock(lists, manager, index, parts);
    }
    // Mechanics load with the save, so an empty read is tried again later.
    if (parts.empty()) {
        return nullptr;
    }
    MarkStatSlots(parts);
    std::ranges::stable_sort(parts, [](const Part& a, const Part& b) {
        if (a.slot != b.slot) {
            return a.slot < b.slot;
        }
        if (a.skin != b.skin) {
            return a.skin < b.skin;
        }
        if (a.skin != Skin::None) {
            return std::tie(a.finish, a.label) < std::tie(b.finish, b.label);
        }
        // A part with no numeral, such as a named exhaust, goes after the numbered ones.
        const std::int32_t numberA = a.number < 0 ? INT_MAX : a.number;
        const std::int32_t numberB = b.number < 0 ? INT_MAX : b.number;
        return std::tie(numberA, a.tier, a.label) < std::tie(numberB, b.tier, b.label);
    });
    xt::log::Info("bike shop: {} mechanics, {} parts and paints", stock.size(), parts.size());
    cachedFor = data;
    cached = std::move(parts);
    return &cached;
}

}
