#pragma once

namespace tdgm::game::progress_xp {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingXpScale();

// Game thread. Scales the XP the game gives at every difficulty, through the player's difficulty data. 1 puts the
// game's own values back. Returns false when it could not act yet.
bool SetXpScale(float scale);

}
