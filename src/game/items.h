#pragma once

#include <cstdint>
#include <optional>

namespace tdgm::game::items {

// The kinds a refill tops up. Throwables, distractions and traps are kinds of ammo, told apart by the item wheel tag
// on their weapon item, the same tag the wheel groups them by.
enum class Kind : std::uint8_t { Ammo, Throwables, Distractions, Traps, Meds, Materials };

// Null when everything the refill needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingAmmo();
// Throwables, distractions and traps.
const char* MissingThrown();
const char* MissingMeds();
const char* MissingMaterials();
// Null when any refill works.
const char* MissingAny();

// Game thread. Tops every item of the kind up to what the player can carry and logs each item it raised. Returns
// how many items it raised, or empty before the player's inventory exists.
std::optional<int> Refill(Kind kind);
// Every kind this game build supports.
std::optional<int> RefillAll();

}
