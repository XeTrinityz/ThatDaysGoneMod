#include "game/items_keep.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "game/items_sets.h"
#include "sdk/names.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>

namespace tdgm::game::items_keep {
using namespace items_kit;

namespace {

namespace names = sdk::names;
using sdk::ue::UObject;
using Clock = std::chrono::steady_clock;
using items::Kind;

// Often enough that a thrown item is back before the next throw, rare enough to stay cheap.
constexpr auto kInterval = std::chrono::milliseconds(250);
// An added weapon item counts only once its blueprint loads, so it is not added again until this has passed.
constexpr auto kAddWait = std::chrono::seconds(3);
constexpr std::size_t kKindCount = 6;
constexpr std::size_t kAmmoIdCount = 256;

// Game thread only.
std::array<Clock::time_point, kKindCount> nextRun{};
std::array<Clock::time_point, kAmmoIdCount> nextAdd{};

// The same top-up as the refill. A thrown item at none is added as its weapon item, which also puts it back in the
// item wheel. A set count reaches it only while it sits in the wheel.
void KeepTargets(UObject* inventory, const items_sets::Set& set, Kind kind, Clock::time_point now)
{
    for (const items_sets::Target& target : set.targets) {
        const auto most = AmmoCall(inventory, names::kGetAmmoMaxCount, target.ammo);
        const auto held = AmmoCall(inventory, names::kGetAmmoCount, target.ammo);
        if (!most || !held || *most <= 0 || *held >= *most) {
            continue;
        }
        if (*held > 0) {
            SetAmmo(inventory, target.ammo, *most);
            continue;
        }
        auto& next = nextAdd[target.ammo];
        if (now >= next) {
            next = now + kAddWait;
            AddItem(inventory, target.item, *most);
            xt::log::Info("keep {}: added {} up to {}", items_sets::KindName(kind), ItemName(target.item), *most);
        }
    }
}

void KeepItems(UObject* inventory, const items_sets::Set& set)
{
    for (UObject* item : set.items) {
        const std::int32_t room = Room(inventory, item).value_or(0);
        if (room > 0) {
            AddItem(inventory, item, room);
        }
    }
}

}

bool Keep(Kind kind)
{
    const Clock::time_point now = Clock::now();
    auto& next = nextRun[static_cast<std::size_t>(kind)];
    if (now < next) {
        return true;
    }
    // Set first, so a failed lookup is not tried again every frame.
    next = now + kInterval;
    UObject* inventory = Inventory();
    // The cached set is rebuilt only when the save or the loot slots change, so a run walks no item table.
    const items_sets::Set* set = inventory ? items_sets::Cached(inventory, kind) : nullptr;
    if (!set) {
        return false;
    }
    KeepTargets(inventory, *set, kind, now);
    KeepItems(inventory, *set);
    return true;
}

}
