#include "game/items_empty.h"

#include "xt/core/log.h"
#include "game/items_kit.h"
#include "game/items_sets.h"
#include "game/progress.h"
#include "sdk/names.h"

#include <cstdint>

namespace tdgm::game::items_empty {
using namespace items_kit;

namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

int EmptyTargets(UObject* inventory, const items_sets::Set& set, const char* kind)
{
    int emptied = 0;
    for (const items_sets::Target& target : set.targets) {
        const std::int32_t held = AmmoCall(inventory, names::kGetAmmoCount, target.ammo).value_or(0);
        if (held <= 0 || !SetAmmo(inventory, target.ammo, 0)) {
            continue;
        }
        const std::int32_t after = AmmoCall(inventory, names::kGetAmmoCount, target.ammo).value_or(held);
        xt::log::Info("empty {}: {} {} -> {}", kind, ItemName(target.item), held, after);
        if (after < held) {
            ++emptied;
        }
    }
    return emptied;
}

// A slot the game made for the item at load stays in place at zero. Any other slot is freed.
int EmptyItems(UObject* inventory, const items_sets::Set& set, const char* kind)
{
    int emptied = 0;
    for (UObject* item : set.items) {
        const std::int32_t held = ItemCount(inventory, item).value_or(0);
        if (held <= 0 || !RemoveItem(inventory, item, held)) {
            continue;
        }
        const std::int32_t after = ItemCount(inventory, item).value_or(held);
        xt::log::Info("empty {}: {} {} -> {}", kind, ItemName(item), held, after);
        if (after < held) {
            ++emptied;
        }
    }
    return emptied;
}

}

std::optional<int> Empty(items::Kind kind)
{
    const char* name = items_sets::KindName(kind);
    UObject* inventory = Inventory();
    const auto set = inventory ? items_sets::Build(inventory, kind) : std::nullopt;
    if (!set) {
        xt::log::Info("empty {}: inventory not ready", name);
        return std::nullopt;
    }
    const int emptied = EmptyTargets(inventory, *set, name) + EmptyItems(inventory, *set, name);
    xt::log::Info("empty {}: emptied {}", name, emptied);
    return emptied;
}

std::optional<int> EmptyAll()
{
    using items::Kind;
    std::optional<int> total;
    const auto add = [&total](std::optional<int> emptied) {
        if (emptied) {
            total = total.value_or(0) + *emptied;
        }
    };
    if (!items::MissingAmmo()) {
        add(Empty(Kind::Ammo));
    }
    if (!items::MissingThrown()) {
        for (Kind kind : {Kind::Throwables, Kind::Distractions, Kind::Traps}) {
            add(Empty(kind));
        }
    }
    if (!items::MissingMeds()) {
        add(Empty(Kind::Meds));
    }
    if (!items::MissingMaterials()) {
        add(Empty(Kind::Materials));
    }
    if (!progress::MissingScrap()) {
        // Scrap counts once, as Refill Everything counts it.
        if (const auto removed = progress::EmptyScrap()) {
            add(*removed > 0 ? 1 : 0);
        }
    }
    xt::log::Info("empty all: emptied {}", total.value_or(-1));
    return total;
}

}
