#pragma once

namespace tdgm::game::threats_stealth {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingInvisible();

// Game thread. On turns off AI sight and hearing of the player, makes every NPC that knows where you are lose
// track, hides the player from crowds and makes every crowd group ignore everyone. Off puts each back.
// Returns false when it could not act yet, for example before the world is loaded.
bool SetInvisible(bool on);

}
