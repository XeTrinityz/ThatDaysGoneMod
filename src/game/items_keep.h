#pragma once

#include "game/items.h"

// Keeps a kind at its carry limit while a toggle is on.
namespace tdgm::game::items_keep {

// Game thread, every frame while on. A few times a second it tops every item the kind's refill fills back up to what
// the player can carry. Returns false before the player's inventory exists. Turning it off has nothing to put back.
bool Keep(items::Kind kind);

}
