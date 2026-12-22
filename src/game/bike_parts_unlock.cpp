#include "game/bike_parts.h"

#include "xt/core/log.h"
#include "game/bike_accents.h"
#include "game/bike_paint.h"
#include "game/bike_parts_own.h"
#include "game/bike_parts_shop.h"
#include "sdk/engine.h"

#include <algorithm>
#include <optional>

namespace tdgm::game::bike_parts {
namespace {

namespace own = bike_parts_own;
namespace paint = bike_paint;
namespace shop = bike_parts_shop;
using sdk::ue::FName;
using sdk::ue::UObject;
using shop::Part;
using shop::Skin;

bool IsPaint(const Part& part)
{
    return part.skin != Skin::None;
}

}

Unlock UnlockAllParts()
{
    const auto* parts = shop::Parts();
    UObject* storage = parts ? own::Storage() : nullptr;
    if (!storage) {
        return {"Not loaded yet."};
    }
    Unlock result;
    for (const Part& part : *parts) {
        if (!IsPaint(part) && part.item && own::Add(storage, part.item)) {
            xt::log::Info("unlock bike parts: {}", part.key);
            ++result.added;
        }
    }
    return result;
}

Unlock UnlockAllPaints()
{
    const auto* parts = shop::Parts();
    UObject* storage = parts ? own::Storage() : nullptr;
    if (!storage) {
        return {"Not loaded yet."};
    }
    Unlock result;
    for (const Part& part : *parts) {
        if (IsPaint(part) && paint::Unlock(storage, part.tag)) {
            xt::log::Info("unlock bike paints: {}", part.key);
            ++result.added;
        }
    }
    for (const FName tag : bike_accents::Tags()) {
        if (paint::Unlock(storage, tag)) {
            xt::log::Info("unlock bike paints: {}", sdk::engine::NameToString(tag));
            ++result.added;
        }
    }
    return result;
}

std::optional<readout::Value> OwnedParts()
{
    const auto* parts = shop::Parts();
    const UObject* storage = parts ? own::Storage() : nullptr;
    if (!storage) {
        return std::nullopt;
    }
    const auto owned = own::Owned(storage);
    readout::Value value{0, 0};
    for (const Part& part : *parts) {
        if (!IsPaint(part)) {
            ++*value.max;
            value.value += owned.contains(part.item) ? 1 : 0;
        }
    }
    return value;
}

std::optional<readout::Value> UnlockedPaints()
{
    const auto* parts = shop::Parts();
    const UObject* storage = parts ? own::Storage() : nullptr;
    const auto unlocked = storage ? paint::Unlocked(storage) : std::nullopt;
    if (!unlocked) {
        return std::nullopt;
    }
    readout::Value value{0, 0};
    const auto count = [&](FName wanted) {
        ++*value.max;
        const bool has = std::ranges::any_of(
            *unlocked, [&](FName tag) { return tag.index == wanted.index && tag.number == wanted.number; });
        value.value += has ? 1 : 0;
    };
    for (const Part& part : *parts) {
        if (IsPaint(part)) {
            count(part.tag);
        }
    }
    for (const FName tag : bike_accents::Tags()) {
        count(tag);
    }
    return value;
}

}
