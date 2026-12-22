#pragma once


namespace tdgm::game::weapons_fire {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingReloadSpeed();
const char* MissingRapidFire();

// Game thread, every frame while the scale is not 1. Reload speed multiplies the pawn's reload play rate by the scale.
// The game's own value is read each frame, so one the game sets later is kept, and 1 writes it back.
bool SetReloadSpeed(float scale);

// Game thread, every frame while the scale is not 1. Acts on the gun in the player's hands. Divides the time between
// shots in the base config and in parts that bring their own, then rebuilds. 1 puts every value back and rebuilds.
bool SetRapidFire(float scale);

}
