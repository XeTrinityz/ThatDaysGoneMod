#pragma once

#include "game/progress.h"

namespace tdgm::game::discover {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Marks every ambush camp, NERO checkpoint and NERO research site the save tracks as discovered, the way
// walking up to one does. Ambush camp icons show at once. Nothing is cleared or taken. The game keeps it only once it
// saves, and loading an older save undoes it. Logs a count per kind. The count is how many it discovered.
progress::Change DiscoverAll();

}
