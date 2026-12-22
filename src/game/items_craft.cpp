#include "game/items_craft.h"

#include "xt/core/hooks.h"
#include "xt/core/log.h"
#include "game/items.h"
#include "game/items_kit.h"
#include "game/items_sets.h"
#include "sdk/engine.h"
#include "sdk/offsets.h"
#include "sdk/ue.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace tdgm::game::items_craft {
using namespace items_kit;

namespace {

using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;

// Soon enough after a craft that the menu barely shows the drop.
constexpr auto kInterval = std::chrono::milliseconds(250);

// The game's count of what the player holds toward one recipe requirement. The craft menu, the item wheel, the
// craftable check and the craft itself all read it.
using HeldCountFn = std::int32_t (*)(void* owned, const std::byte* requirement);
// Adds scrap for a positive delta and removes it for a negative one. AdjustScrapCount, RemoveScrapCount and the bike
// repair tick all end here.
using ScrapAdjustFn = std::int64_t (*)(void* storage, std::int32_t delta);

HeldCountFn realHeldCount = nullptr;
ScrapAdjustFn realScrapAdjust = nullptr;
std::atomic<bool> enabled = false;

// Game thread only.
bool hooked = false;
bool hookFailed = false;

struct Kept {
    UObject* item;
    std::int32_t count;
};
UObject* keptInventory = nullptr;
std::vector<Kept> kept;
Clock::time_point nextCheck{};

// A recipe check counts a requirement as met when the count reaches the amount it needs, so that amount is enough.
std::int32_t HeldCountDetour(void* owned, const std::byte* requirement)
{
    xt::hooks::Guard guard;
    const std::int32_t held = realHeldCount(owned, requirement);
    if (!enabled.load(std::memory_order_relaxed)) {
        return held;
    }
    return std::max(held, sdk::ue::Read<std::int32_t>(requirement, sdk::offsets::kCraftNeedCount));
}

// The removal still runs and is then undone, so whatever the caller does with the result stays as the game wrote it.
std::int64_t ScrapAdjustDetour(void* storage, std::int32_t delta)
{
    xt::hooks::Guard guard;
    const std::int64_t result = realScrapAdjust(storage, delta);
    if (delta < 0 && delta != std::numeric_limits<std::int32_t>::min() &&
        enabled.load(std::memory_order_relaxed)) {
        realScrapAdjust(storage, -delta);
    }
    return result;
}

void* Target(const sdk::offsets::Pattern& pattern)
{
    return reinterpret_cast<void*>(sdk::engine::Resolve(pattern).address);
}

bool Install()
{
    if (hooked || hookFailed) {
        return hooked;
    }
    void* held = Target(sdk::offsets::kCraftHeldCount);
    void* scrap = Target(sdk::offsets::kScrapAdjust);
    hooked = held && scrap && xt::hooks::Create("CraftHeldCount", held, &HeldCountDetour, &realHeldCount) &&
             xt::hooks::Create("ScrapAdjust", scrap, &ScrapAdjustDetour, &realScrapAdjust);
    hookFailed = !hooked;
    if (hookFailed) {
        xt::log::Error("free crafting: hooks failed, it stays off until restart");
    }
    return hooked;
}

// A craft removes its materials before it adds what it makes. Each Materials tab item that dropped since the last
// check is added back to its old count. A rise becomes the new count to hold.
void KeepMaterials()
{
    const Clock::time_point now = Clock::now();
    if (now < nextCheck) {
        return;
    }
    nextCheck = now + kInterval;
    UObject* inventory = Inventory();
    const items_sets::Set* set = inventory ? items_sets::Cached(inventory, items::Kind::Materials) : nullptr;
    if (!set) {
        return;
    }
    if (inventory != keptInventory) {
        keptInventory = inventory;
        kept.clear();
    }
    // An item whose slot emptied drops out of the set, so the list only grows.
    for (UObject* item : set->items) {
        if (std::ranges::none_of(kept, [&](const Kept& entry) { return entry.item == item; })) {
            kept.push_back({item, ItemCount(inventory, item).value_or(0)});
        }
    }
    for (Kept& entry : kept) {
        const auto count = ItemCount(inventory, entry.item);
        if (!count) {
            continue;
        }
        if (*count < entry.count) {
            AddItem(inventory, entry.item, entry.count - *count);
            xt::log::Info("free crafting: {} {} -> {}", ItemName(entry.item), *count,
                            ItemCount(inventory, entry.item).value_or(-1));
        } else {
            entry.count = *count;
        }
    }
}

}

const char* MissingFreeCrafting()
{
    const bool found = Target(sdk::offsets::kCraftHeldCount) && Target(sdk::offsets::kScrapAdjust) &&
                       !items::MissingMaterials();
    return found ? nullptr : "Needs the recipe count function. Not found in this game build.";
}

bool SetFreeCrafting(bool on)
{
    if (!on) {
        enabled = false;
        keptInventory = nullptr;
        kept.clear();
        return true;
    }
    if (!Install()) {
        return false;
    }
    enabled = true;
    KeepMaterials();
    return true;
}

}
