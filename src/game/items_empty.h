#pragma once

#include "game/items.h"

#include <optional>

// Empties each refill kind, for testing refills and for players who want to start a kind over.
namespace tdgm::game::items_empty {

// Game thread. Sets every item the refill of the kind fills to zero, through the game's own remove paths, and logs
// each. Gun ammo loses its reserve only, the clip stays. A thrown item at zero leaves the item wheel. Returns how many
// it emptied, or empty before the inventory exists.
std::optional<int> Empty(items::Kind kind);
// Every kind this game build supports, and scrap.
std::optional<int> EmptyAll();

}
