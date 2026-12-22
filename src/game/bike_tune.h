#pragma once

namespace tdgm::game::bike_tune {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingTopSpeed();
const char* MissingBoost();
const char* MissingFillSaddlebags();

// Game thread. Sets the top speed of the vehicle you ride to its own max speed times scale, so engine upgrades
// still count. A scale of 1 puts back the game's limit. True while you are not riding, as there is nothing to do.
bool SetTopSpeedScale(float scale);
// Boosts the vehicle you ride for a few seconds. It needs no nitrous part and does not drain the reserve.
bool Boost();
// Fills every saddlebag ammo slot to its max.
bool FillSaddlebags();

}
