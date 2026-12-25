#pragma once

namespace tdgm::game::world_horde {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingHordeSize();

// Game thread. scale multiplies the game's cap on crowd members out at once, so 1 puts the game's own back. A lower
// cap only stops new ones, the ones already out stay. False when it could not act yet, for example before the crowd
// exists.
bool SetHordeSize(float scale);

}
