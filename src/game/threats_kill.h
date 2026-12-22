#pragma once

#include "sdk/ue.h"

#include <optional>
#include <vector>

namespace tdgm::game::threats_kill {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingKillNearby();

// Game thread. Kills every hostile pawn and every horde and crowd member within the radius, in metres. Empty before
// the world is loaded, otherwise how many died.
std::optional<int> KillNearby(float metres);

// Game thread. Every pawn hostile to the player within the radius, in metres, as the AI manager lists them. Dead
// pawns can still be on it. Empty before the world is loaded.
std::vector<sdk::ue::UObject*> NearbyEnemies(float metres);

}
