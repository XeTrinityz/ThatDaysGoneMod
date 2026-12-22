#pragma once

namespace tdgm::game::camera {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingFov();

// Game thread. A value of 0 or less hands the field of view back to the game.
bool SetFov(float degrees);

}
