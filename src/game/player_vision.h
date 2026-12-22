#pragma once

namespace tdgm::game::player_vision {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingRange();

// Game thread. Scales how far Survival Vision reaches, before and after its skill upgrade. 1 puts the game's own
// distance back.
bool SetRangeScale(float scale);

}
