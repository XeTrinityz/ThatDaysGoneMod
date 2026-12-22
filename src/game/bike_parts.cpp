#include "game/bike_parts.h"

#include "xt/core/log.h"
#include "game/bike_paint.h"
#include "game/bike_parts_own.h"
#include "game/bike_parts_shop.h"
#include "game/session.h"
#include "sdk/names.h"

#include <algorithm>
#include <map>
#include <optional>
#include <tuple>
#include <unordered_set>
#include <vector>

namespace tdgm::game::bike_parts {
namespace {

namespace names = sdk::names;
namespace own = bike_parts_own;
namespace paint = bike_paint;
namespace shop = bike_parts_shop;
using sdk::ue::FName;
using sdk::ue::UObject;
using shop::Part;
using shop::Skin;

bool Same(FName a, FName b)
{
    return a.index == b.index && a.number == b.number;
}

bool Shown(const Part& part, Show show)
{
    if (part.skin != Skin::None) {
        return false;
    }
    switch (show) {
    case Show::All:
        return true;
    case Show::Stats:
        return part.slotHasStats;
    case Show::Looks:
        return !part.slotHasStats;
    }
    return true;
}

bool Shown(const Part& part, Paints show, std::size_t finish)
{
    if (part.skin == Skin::None) {
        return false;
    }
    if (part.finish >= 0 && static_cast<std::size_t>(part.finish) != finish) {
        return false;
    }
    switch (show) {
    case Paints::All:
        return true;
    case Paints::Paint:
        return part.skin == Skin::Paint;
    case Paints::Frame:
        return part.skin == Skin::Frame;
    case Paints::Decals:
        return part.skin == Skin::Decal;
    }
    return true;
}

// What the storage holds, read once for a whole list.
struct State {
    std::unordered_set<const UObject*> owned;
    std::unordered_set<const UObject*> fitted;
    std::vector<FName> unlocked;
    std::optional<FName> fittedSkins[3];
};

State ReadState(const UObject* storage)
{
    State state{own::Owned(storage), own::Fitted(storage), paint::Unlocked(storage).value_or(std::vector<FName>{}),
                {}};
    state.fittedSkins[0] = paint::Fitted(storage, Skin::Paint);
    state.fittedSkins[1] = paint::Fitted(storage, Skin::Frame);
    state.fittedSkins[2] = paint::Fitted(storage, Skin::Decal);
    return state;
}

const char* StateText(const Part& part, const State& state)
{
    if (part.skin == Skin::None) {
        if (state.fitted.contains(part.item)) {
            return "Fitted";
        }
        return state.owned.contains(part.item) ? "Owned" : "Locked";
    }
    if (part.skin != Skin::Other) {
        const auto& fitted = state.fittedSkins[static_cast<int>(part.skin) - static_cast<int>(Skin::Paint)];
        if (fitted && Same(*fitted, part.tag)) {
            return "Fitted";
        }
    }
    const bool unlocked =
        std::ranges::any_of(state.unlocked, [&](FName tag) { return Same(tag, part.tag); });
    return unlocked ? "Owned" : "Locked";
}

template <typename Filter>
std::vector<Row> RowsWhere(Filter shown)
{
    std::vector<Row> rows;
    const auto* parts = shop::Parts();
    const UObject* storage = parts ? own::Storage() : nullptr;
    if (!storage) {
        return rows;
    }
    const State state = ReadState(storage);
    for (const Part& part : *parts) {
        if (shown(part)) {
            rows.push_back({part.key, part.label, StateText(part, state), part.heading});
        }
    }
    return rows;
}

const char* FitPart(UObject* storage, const Part& part)
{
    UObject* bike = session::Bike();
    if (!bike) {
        return "No bike found.";
    }
    if (own::Fitted(storage).contains(part.item)) {
        return nullptr;
    }
    const bool added = own::Add(storage, part.item);
    const bool fitted = own::Equip(storage, part.item, bike);
    xt::log::Info("bike part: {} newly owned {}, fitted {}", part.key, added, fitted);
    return fitted ? nullptr : "The game refused it.";
}

const char* FitPaint(UObject* storage, const Part& part)
{
    const bool added = paint::Unlock(storage, part.tag);
    if (part.skin == Skin::Other) {
        xt::log::Info("bike paint: {} newly unlocked {}, no paint slot", part.key, added);
        return added ? "Unlocked. It has no paint slot." : "Owned. It has no paint slot.";
    }
    const bool applied = paint::Apply(storage, part.tag, part.skin);
    xt::log::Info("bike paint: {} newly unlocked {}, applied {}", part.key, added, applied);
    return applied ? nullptr : "The game refused it.";
}

}

const char* MissingParts()
{
    const char* reason = shop::Missing();
    return reason ? reason : own::Missing();
}

const char* MissingPaints()
{
    const char* reason = MissingParts();
    return reason ? reason : paint::Missing();
}

const char* MissingReset()
{
    return own::Missing();
}

std::vector<Row> Rows(Show show)
{
    return RowsWhere([show](const Part& part) { return Shown(part, show); });
}

std::span<const std::string_view> Finishes()
{
    return names::kSkinFinishes;
}

std::vector<Row> PaintRows(Paints show, std::size_t finish)
{
    return RowsWhere([show, finish](const Part& part) { return Shown(part, show, finish); });
}

const char* Fit(std::string_view key)
{
    const auto* parts = shop::Parts();
    UObject* storage = parts ? own::Storage() : nullptr;
    if (!storage) {
        return "Not loaded yet.";
    }
    const auto part = std::ranges::find(*parts, key, &Part::key);
    if (part == parts->end()) {
        return "Part is gone.";
    }
    return part->skin == Skin::None ? FitPart(storage, *part) : FitPaint(storage, *part);
}

Upgrade MaxBike()
{
    const auto* parts = shop::Parts();
    UObject* storage = parts ? own::Storage() : nullptr;
    UObject* bike = session::Bike();
    if (!storage || !bike) {
        xt::log::Info("max bike: no {}", !parts ? "mechanic parts" : storage ? "bike" : "part storage");
        return {parts ? "No bike found." : "No mechanic parts found."};
    }
    std::map<std::int32_t, const Part*> best;
    for (const Part& part : *parts) {
        if (part.skin != Skin::None || !part.slotHasStats || !part.item) {
            continue;
        }
        const Part*& pick = best[part.slot];
        // Ties go to the later part, since the list runs from stock upward.
        if (!pick || std::tie(part.tier, part.price) >= std::tie(pick->tier, pick->price)) {
            pick = &part;
        }
    }
    std::vector<const Part*> order;
    for (const auto& [slot, part] : best) {
        order.push_back(part);
    }
    // A part can name the frame it needs, so the frame goes first.
    std::ranges::stable_partition(order, [](const Part* part) { return part->heading == names::kFrame; });
    Upgrade result;
    const auto fitted = own::Fitted(storage);
    for (const Part* part : order) {
        if (fitted.contains(part->item)) {
            xt::log::Info("max bike: {} already has {}", part->heading, part->key);
            continue;
        }
        const bool added = own::Add(storage, part->item);
        const bool done = own::Equip(storage, part->item, bike);
        xt::log::Info("max bike: {} {} tier {} price {}, newly owned {}, fitted {}", part->heading, part->key,
                        part->tier, part->price, added, done);
        result.fitted += done ? 1 : 0;
    }
    return result;
}

const char* ResetBike()
{
    UObject* storage = own::Storage();
    UObject* bike = session::Bike();
    if (!storage || !bike) {
        return "No bike found.";
    }
    const bool done = own::EquipDefaults(storage, bike);
    xt::log::Info("reset bike: {}", done ? "done" : "failed");
    return done ? nullptr : "The game refused it.";
}

}
