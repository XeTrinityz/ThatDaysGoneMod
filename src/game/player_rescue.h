#pragma once

namespace tdgm::game::player_rescue {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingKill();

// Game thread. Kills Deacon the game's own way, so it respawns him at the last checkpoint. It also frees a grab kill
// that is stuck on a black screen. False before the player is spawned.
bool KillDeacon();

}
