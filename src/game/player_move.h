#pragma once

namespace tdgm::game::player_move {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingMoveSpeed();
const char* MissingNoclip();

// Game thread. Takes a multiplier, and 1 puts the game's own speed back.
bool SetMoveSpeed(float scale);

// Game thread. While on, the pawn has no collision and no movement of its own. The move keys fly it the way the
// camera looks, metresPerSecond fast. Turned off, it gets its collision back and lands on the ground under it.
bool SetNoclip(bool on, float metresPerSecond);

}
