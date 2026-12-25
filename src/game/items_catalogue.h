#pragma once

#include "game/items_browse.h"
#include "sdk/ue.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

// What the item browser lists for each kind, before counts.
namespace tdgm::game::items_catalogue {

struct Item {
    sdk::ue::UObject* item = nullptr;
    // Set for ammo, throwables, distractions and traps, which are counted by ammo ID.
    std::optional<std::uint8_t> ammo;
    // Guns go to the locker.
    bool gun = false;
    // Deacon carries one melee weapon, so a new one takes the place of the one he holds.
    bool melee = false;
    // A gun's condition, 1 for Junk to 5 for Special Forces. 0 for none.
    int condition = 0;
    // Thrown items at none are added as their weapon item, since a set count reaches them only in the item wheel.
    bool thrown = false;
    // Carried one at most, so it shows as owned or not.
    bool single = false;
    // The section's place in the tab. Names sort inside it.
    std::size_t group = 0;
    std::string key;
    std::string label;
    std::string section;
};

// Game thread. Every item of the kind, unsorted. Items with no name in the game are left out, and so are weapons a
// player can't own. Empty when a lookup failed.
std::optional<std::vector<Item>> Build(items_browse::Kind kind, sdk::ue::UObject* inventory);

}
