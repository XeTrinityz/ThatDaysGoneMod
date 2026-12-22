#pragma once

namespace tdgm::game::hud {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingHideHud();

// Game thread. Calls the game only when the HUD or the wanted state changes.
bool SetHidden(bool hidden);

}
