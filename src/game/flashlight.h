#pragma once

namespace tdgm::game::flashlight {

// The parts of the player's flashlight beam the menu can scale.
enum class Beam { Brightness, Width, Reach };

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingFlashlight();

// Game thread. Scales one part of the beam from the game's own value. Called every frame while it is not 1, so a
// value the game sets again is picked up as the new stock. 1 puts the game's value back.
bool SetScale(Beam beam, float scale);

}
