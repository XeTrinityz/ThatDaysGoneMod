#pragma once

namespace tdgm::game::weapons_aim {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingPerfectLockOn();

// Game thread, every frame while on. Lifts the player's lock-on accuracy modifier so the hit chance cap is 1, and
// keeps the gun in hand at full hit chance. Off puts the game's modifier back.
bool SetPerfectLockOn(bool on);

}
