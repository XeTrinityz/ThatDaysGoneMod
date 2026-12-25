#pragma once

namespace tdgm::game::combat {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingFreezeEnemies();
const char* MissingOneHitKill();

// Game thread, every frame while on. Stops hostile pawns near the player and their AI in place, and catches new
// arrivals. Off, or a pawn that dies, gets its own time back. Horde members are crowd sim and are not stopped.
bool SetFreezeEnemies(bool on);

// Game thread, every frame while on. A hostile pawn near the player that loses health to a player hit takes a
// finishing blow through the game's own damage. Allies, the player and horde members are left alone.
bool SetOneHitKill(bool on);

}
