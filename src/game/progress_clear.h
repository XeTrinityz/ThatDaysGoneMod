#pragma once

namespace tdgm::game::progress_clear {

enum class Outcome {
    Done,
    // No world or player yet, for example on the title screen.
    NotLoaded,
    // A Horde Assault run is active, where the game keeps a separate copy.
    InHordeAssault,
    // Everything was already done.
    Nothing,
    // The game refused a call. The log says which.
    Failed,
};

struct Change {
    Outcome outcome;
    int count = 0;
};

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingCheckpoints();
const char* MissingHordeAssaultItems();

// Game thread. These change the save for good and log what they changed.
// Marks every NERO checkpoint discovered, cleared and its injector used through the game's own setters. The game
// counts a checkpoint done only once its injector is used. No boost is given. The count is how many it finished.
Change ClearCheckpoints();
// Gives every Horde Assault skin, bike skin, ring and patch through the game's own call. Rings and patches come
// fully upgraded. The game may unlock Horde Assault achievements on the way.
Change GiveHordeAssaultItems();

}
