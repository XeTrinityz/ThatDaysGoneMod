#pragma once

namespace tdgm::game::weapons_sway {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingNoSway();

// Game thread, every frame while on. Acts on the gun in the player's hands. Zeroes the aim sway on the live config
// again whenever a rebuild brings it back, and off writes the game's values back.
bool SetNoSway(bool on);

}
