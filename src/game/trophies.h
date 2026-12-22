#pragma once

#include "game/progress.h"
#include "game/readout.h"

#include <optional>

namespace tdgm::game::trophies {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingUnlockAll();

// Game thread. Unlocks every achievement that is still locked, the way the game does when one is earned. The game
// sends each one to Steam, so this is for good. The count is how many it asked the game to unlock.
progress::Change UnlockAll();

// Game thread. Cheap read for the menu, with no logging. Unlocked achievements out of all of them.
std::optional<readout::Value> Unlocked();

}
