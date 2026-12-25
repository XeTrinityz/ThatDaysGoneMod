#pragma once

namespace tdgm::game::player_grapple {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingAutoEscape();

// Game thread, every frame while on. Shows the button mash as won and breaks out of the grab the way a won mash does,
// as soon as the mash starts. Nothing in the game is changed while no grab is on, so off only forgets the grab.
bool SetAutoEscape(bool on);

// Game thread. True while the player is in a grab, or a grab has picked its kill animation.
bool InGrab();

}
