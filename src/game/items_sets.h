#pragma once

#include "game/items.h"
#include "game/readout.h"
#include "sdk/ue.h"

#include <cstdint>
#include <optional>
#include <vector>

// What each refill and empty covers, so both always reach the same items.
namespace tdgm::game::items_sets {

using items::Kind;

// One ammo ID, and the weapon or ammo item that adds it.
struct Target {
    sdk::ue::UObject* item;
    std::uint8_t ammo;
};

// Ammo, throwables, distractions and traps are counted by ammo ID in targets. Meds and materials are items.
struct Set {
    std::vector<Target> targets;
    std::vector<sdk::ue::UObject*> items;
};

const char* KindName(Kind kind);
// True when the weapon type entries the sets need exist in this game build.
bool HasWeaponTypes();

// Game thread. Built fresh. Empty when a lookup failed.
std::optional<Set> Build(sdk::ue::UObject* inventory, Kind kind);
// Game thread, for readouts. Kept until the item manager, the inventory or the loot slots change.
const Set* Cached(sdk::ue::UObject* inventory, Kind kind);

// Game thread, for a readout. What the player holds of every item in the kind's set, out of what they can carry.
// Empty before the inventory exists. It never logs.
std::optional<readout::Value> Held(Kind kind);

}
