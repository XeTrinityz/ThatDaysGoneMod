#include "game/collectibles.h"

#include "xt/core/log.h"
#include "game/completion.h"
#include "game/session.h"
#include "game/tags.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tdgm::game::collectibles {
namespace {

namespace names = sdk::names;
using progress::Change;
using progress::Outcome;
using sdk::ue::FName;
using sdk::ue::UObject;

struct Kind {
    std::string_view label;
    // The tag list each region keeps for this kind. Empty when the regions do not list the kind.
    std::string_view list;
    // A piece of the tag name that marks the kind when the regions do not list it.
    std::string_view needle;
};

// The regions list only the collectibles found out in the world. Radio broadcasts and some NERO intel come from jobs,
// so every kind is taken from the game's whole collectible table.
// In the order of the game's Collectibles screen.
constexpr Kind kKinds[] = {
    {"Characters", names::kCharacterCollectibles, {}},
    {"NERO Intel", names::kNeroRecorderCollectibles, {}},
    {"Sarah's Lab Notes", {}, names::kTagSarah},
    {"Radio Free Oregon", {}, names::kTagFreeOregon},
    {"Colonel Garrett's Speeches", {}, names::kTagSpeechesOnTheMount},
    {"RIP Sermons", names::kRIPSermonCollectibles, {}},
    {"Tourism", names::kTourismCollectibles, {}},
    {"Historical Markers", names::kHistoricalMarkerCollectibles, {}},
    {"Herbology", names::kHerbologyCollectibles, {}},
    {"Camp Guitarist", {}, names::kTagGuitar},
    {"All", {}, {}},
};
constexpr std::size_t kKindCount = std::size(kKinds);
constexpr std::size_t kAll = kKindCount - 1;
constexpr std::size_t kNoKind = kKindCount;

constexpr auto kLabels = [] {
    std::array<std::string_view, kKindCount> labels{};
    for (std::size_t i = 0; i < labels.size(); ++i) {
        labels[i] = kKinds[i].label;
    }
    return labels;
}();

// Collectible ids are one byte, and id 0 is kCollectibleID_None.
constexpr int kIdCount = 256;
// An item carries a handful of tags. More than this means the array header was not read right.
constexpr std::int32_t kMaxItemTags = 64;

struct Item {
    std::uint8_t id;
    std::vector<std::string> tags;
};

struct Table {
    UObject* manager = nullptr;
    std::array<std::vector<std::uint8_t>, kKindCount> ids;
};

// Game thread only.
std::optional<Table> table;
// A table that cannot be read is logged once, not on every readout.
bool buildWarned = false;

bool HasFunction(std::string_view className, std::string_view function)
{
    return sdk::reflect::FindFunction(sdk::reflect::FindClass(className), function) != nullptr;
}

bool IsOfClass(const UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

UObject* Inventory()
{
    return sdk::call::CallGetter(session::PlayerController(), names::kGetInventoryComponent);
}

UObject* ItemManager()
{
    // GetInventoryItemManager is static, so it is called on the class default object.
    return sdk::call::CallGetter(sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kInventoryItemManager)),
                                 names::kGetInventoryItemManager);
}

std::optional<std::uint8_t> IdOf(UObject* item)
{
    sdk::call::Params id(sdk::reflect::FindFunction(sdk::ue::ClassOf(item), names::kGetCollectibleID));
    return sdk::call::Invoke(item, id) ? id.GetByte(names::kReturnValue) : std::nullopt;
}

std::optional<std::uint8_t> IdOfTag(UObject* items, FName tag)
{
    sdk::call::Params find(sdk::reflect::FindFunction(sdk::ue::ClassOf(items), names::kFindItemByTag));
    if (!tags::Set(find, names::kTag, tag) || !sdk::call::Invoke(items, find)) {
        return std::nullopt;
    }
    UObject* item = find.GetUObject(names::kReturnValue);
    return item ? IdOf(item) : std::nullopt;
}

std::vector<std::string> ItemTags(const UObject* item)
{
    const sdk::ue::UProperty* field =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kInventoryItem), names::kItemTagContainer);
    // The container's tag array is native, not reflected, so it is read by layout. A container of another size means
    // the layout is not the one this was written for.
    static bool logged = false;
    if (!field || !IsOfClass(field, names::kStructProperty) ||
        sdk::ue::ElementSizeOf(field) != static_cast<std::int32_t>(sdk::offsets::kTagContainerSize)) {
        if (!logged) {
            logged = true;
            xt::log::Warn("collectibles: ItemTagContainer {} size {}", field ? "found" : "missing",
                            field ? sdk::ue::ElementSizeOf(field) : -1);
        }
        return {};
    }
    const std::byte* array =
        reinterpret_cast<const std::byte*>(item) + sdk::ue::OffsetOf(field) + sdk::offsets::kTagContainerTags;
    const auto* data = sdk::ue::Read<const std::byte*>(array, 0);
    const auto count = sdk::ue::Read<std::int32_t>(array, sizeof(void*));
    if (!logged) {
        logged = true;
        xt::log::Info("collectibles: ItemTagContainer at +0x{:X}, first item has {} tags", sdk::ue::OffsetOf(field),
                        count);
    }
    std::vector<std::string> found;
    if (!data || count <= 0 || count > kMaxItemTags) {
        return found;
    }
    for (std::int32_t i = 0; i < count; ++i) {
        const auto tag = sdk::ue::Read<FName>(data, static_cast<std::size_t>(i) * sdk::offsets::kGameplayTagSize);
        found.push_back(sdk::engine::NameToString(tag));
    }
    return found;
}

// Every item of the collectible base type. Its index in that list is its collectible id.
std::optional<std::vector<Item>> AllItems(UObject* items)
{
    const sdk::ue::UProperty* baseType =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kInventoryItem), names::kBaseType);
    const auto type = baseType ? sdk::reflect::EnumValue(sdk::ue::EnumOf(baseType), names::kBaseTypeCollectible)
                               : std::nullopt;
    if (!type) {
        return std::nullopt;
    }
    std::vector<Item> all;
    for (int index = 1; index < kIdCount; ++index) {
        sdk::call::Params find(
            sdk::reflect::FindFunction(sdk::ue::ClassOf(items), names::kFindItemByInventoryTypeAndIndex));
        if (!find.SetByte(names::kType, *type) || !find.SetInt(names::kIndex, index) ||
            !sdk::call::Invoke(items, find)) {
            return std::nullopt;
        }
        UObject* item = find.GetUObject(names::kReturnValue);
        const auto id = item ? IdOf(item) : std::nullopt;
        if (id && *id != 0) {
            all.push_back({*id, ItemTags(item)});
        }
    }
    return all;
}

std::string Parent(const std::string& tag)
{
    const auto dot = tag.rfind('.');
    return dot == std::string::npos ? std::string{} : tag.substr(0, dot);
}

// Sorts every collectible into a kind. The region lists name most of them and a tag piece names the rest. Each
// collectible is logged once with its kind and tag, so a count can be checked against the game's screen.
bool Build()
{
    UObject* items = ItemManager();
    if (!items || !completion::GameMode()) {
        return false;
    }
    if (table && table->manager == items) {
        return true;
    }
    const auto all = AllItems(items);
    if (!all || all->empty()) {
        if (!std::exchange(buildWarned, true)) {
            xt::log::Warn("collectibles: no collectible items read");
        }
        return false;
    }
    std::map<std::uint8_t, std::size_t> byId;
    for (std::size_t i = 0; i < all->size(); ++i) {
        byId[(*all)[i].id] = i;
    }
    std::vector<std::size_t> owner(all->size(), kNoKind);
    for (std::size_t kind = 0; kind < kKindCount; ++kind) {
        if (kKinds[kind].list.empty()) {
            continue;
        }
        const auto listed = completion::RegionTags(kKinds[kind].list);
        if (!listed) {
            if (!std::exchange(buildWarned, true)) {
                xt::log::Warn("collectibles {}: no tags read", kKinds[kind].label);
            }
            return false;
        }
        for (const FName tag : *listed) {
            const auto id = IdOfTag(items, tag);
            const auto at = id ? byId.find(*id) : byId.end();
            if (at == byId.end()) {
                xt::log::Warn("collectibles: no item for {}", sdk::engine::NameToString(tag));
            } else if (owner[at->second] == kNoKind) {
                owner[at->second] = kind;
            }
        }
    }
    for (std::size_t i = 0; i < all->size(); ++i) {
        for (std::size_t kind = 0; kind < kKindCount && owner[i] == kNoKind; ++kind) {
            const std::string_view needle = kKinds[kind].needle;
            for (const std::string& tag : (*all)[i].tags) {
                if (!needle.empty() && tag.find(needle) != std::string::npos) {
                    owner[i] = kind;
                }
            }
        }
    }
    std::map<std::string, std::set<std::size_t>> parentKinds;
    for (std::size_t i = 0; i < all->size(); ++i) {
        for (const std::string& tag : (*all)[i].tags) {
            if (owner[i] != kNoKind) {
                parentKinds[Parent(tag)].insert(owner[i]);
            }
        }
    }
    // A region kind also takes the job ones whose tag sits under a parent that holds that kind and no other. That is
    // how NERO intel from jobs and herbology the regions miss are found. Anything still left is not on the game's
    // screen, such as Item.Collectible.Event, and stays out of every kind.
    for (std::size_t i = 0; i < all->size(); ++i) {
        std::set<std::size_t> kinds;
        for (const std::string& tag : (*all)[i].tags) {
            const auto at = parentKinds.find(Parent(tag));
            if (owner[i] == kNoKind && at != parentKinds.end() && at->second.size() == 1) {
                kinds.insert(*at->second.begin());
            }
        }
        if (kinds.size() == 1 && !kKinds[*kinds.begin()].list.empty()) {
            owner[i] = *kinds.begin();
        }
    }
    Table built{items, {}};
    for (std::size_t i = 0; i < all->size(); ++i) {
        const Item& item = (*all)[i];
        const std::string tag = item.tags.empty() ? std::string{"no tag"} : item.tags.front();
        if (owner[i] == kNoKind) {
            xt::log::Info("collectibles left out: {} {}", static_cast<int>(item.id), tag);
            continue;
        }
        xt::log::Info("collectibles {}: {} {}", kKinds[owner[i]].label, static_cast<int>(item.id), tag);
        built.ids[owner[i]].push_back(item.id);
        built.ids[kAll].push_back(item.id);
    }
    table = std::move(built);
    for (std::size_t kind = 0; kind < kKindCount; ++kind) {
        xt::log::Info("collectibles {}: {} in all", kKinds[kind].label, table->ids[kind].size());
    }
    return true;
}

std::optional<bool> HasCollected(UObject* inventory, std::uint8_t id)
{
    sdk::call::Params params(
        sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kHasUnlockedCollectible));
    if (!params.SetByte(names::kCollectibleID, id) || !sdk::call::Invoke(inventory, params)) {
        return std::nullopt;
    }
    return params.GetBool(names::kReturnValue);
}

bool Collect(UObject* inventory, std::uint8_t id)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(inventory), names::kUnlockCollectible));
    return params.SetByte(names::kCollectibleID, id) && sdk::call::Invoke(inventory, params) &&
           HasCollected(inventory, id).value_or(false);
}

}

const char* MissingCollect()
{
    if (!sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMode), names::kRegionsData)) {
        return "Needs BendGameMode.RegionsData. Not found in this game build.";
    }
    sdk::ue::UClass* regions = sdk::reflect::FindClass(names::kBendRegionsData);
    for (const Kind& kind : kKinds) {
        const std::string_view path[] = {names::kRegions, kind.list};
        if (!kind.list.empty() && !sdk::reflect::PathOffset(regions, path, names::kArrayProperty)) {
            return "Needs the BendRegionsData collectible lists. Not found in this game build.";
        }
    }
    const sdk::ue::UProperty* baseType =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kInventoryItem), names::kBaseType);
    if (!HasFunction(names::kInventoryItemManager, names::kGetInventoryItemManager) ||
        !HasFunction(names::kInventoryItemManager, names::kFindItemByTag) ||
        !HasFunction(names::kInventoryItemManager, names::kFindItemByInventoryTypeAndIndex) ||
        !HasFunction(names::kInventoryItemCollectible, names::kGetCollectibleID) || !baseType ||
        !sdk::reflect::EnumValue(sdk::ue::EnumOf(baseType), names::kBaseTypeCollectible)) {
        return "Needs the InventoryItemManager collectible table. Not found in this game build.";
    }
    const bool found = HasFunction(names::kBendPlayerController, names::kGetInventoryComponent) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kUnlockCollectible) &&
                       HasFunction(names::kPlayerInventoryComponent, names::kHasUnlockedCollectible);
    return found ? nullptr : "Needs PlayerInventoryComponent.UnlockCollectible. Not found in this game build.";
}

std::span<const std::string_view> KindLabels()
{
    return kLabels;
}

Change CollectAll(std::size_t kind)
{
    if (kind >= kKindCount) {
        return {Outcome::Failed};
    }
    UObject* inventory = Inventory();
    if (!inventory || !Build()) {
        xt::log::Info("collectibles: not loaded yet");
        return {Outcome::NotLoaded};
    }
    const auto& ids = table->ids[kind];
    if (ids.empty()) {
        xt::log::Warn("collectibles {}: none in the game's table", kKinds[kind].label);
        return {Outcome::Failed};
    }
    int collected = 0;
    int already = 0;
    int failed = 0;
    for (const std::uint8_t id : ids) {
        const auto has = HasCollected(inventory, id);
        if (!has) {
            ++failed;
        } else if (*has) {
            ++already;
        } else if (Collect(inventory, id)) {
            ++collected;
        } else {
            ++failed;
        }
    }
    xt::log::Info("collectibles {}: {} in all, collected {}, {} already, {} failed", kKinds[kind].label, ids.size(),
                    collected, already, failed);
    if (collected > 0) {
        return {Outcome::Done, collected};
    }
    return {failed > 0 ? Outcome::Failed : Outcome::Nothing};
}

std::optional<readout::Value> Collected(std::size_t kind)
{
    UObject* inventory = Inventory();
    if (kind >= kKindCount || !inventory || !Build() || table->ids[kind].empty()) {
        return std::nullopt;
    }
    std::int64_t done = 0;
    for (const std::uint8_t id : table->ids[kind]) {
        done += HasCollected(inventory, id).value_or(false) ? 1 : 0;
    }
    return readout::Value{done, static_cast<std::int64_t>(table->ids[kind].size())};
}

}
