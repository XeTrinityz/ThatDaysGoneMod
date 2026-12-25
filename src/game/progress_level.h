#pragma once

#include "game/readout.h"

#include <optional>
#include <string>

namespace tdgm::game::progress_level {

// The three stats NERO injectors raise.
enum class Stat { Health, Stamina, Focus };

enum class Outcome {
    Done,
    // No player, XP or ability system yet, for example on the title screen.
    NotLoaded,
    // Already at the top, so there is nothing to add.
    AtMax,
    // The level picked is not above the current one.
    NotHigher,
    // The game says this is not a safe moment to save.
    NotSafe,
    // The game refused a call. The log says which.
    Failed,
};

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingXp();
const char* MissingSetLevel();
const char* MissingInjectors();
const char* MissingSave();

// Game thread. Cheap reads for the menu, with no logging. Empty before the player is spawned.
// The level out of the max level.
std::optional<readout::Value> LevelAndMax();
// The stat's injector level out of its max level.
std::optional<readout::Value> Injectors(Stat stat);

struct Change {
    Outcome outcome;
    // The XP the game really added. Difficulty scales it.
    int gained = 0;
    // The level after the change, or the stat's level for an injector.
    int level = 0;
};

// Game thread. These change the save for good and log what they changed.
// Adds XP through the attribute manager, the same body earned XP goes through. Level ups grant their skill points.
Change AddXp(int amount);
// Raises the level to target, capped at the max level. It never lowers it.
Change SetLevel(int target);
// Raises the stat to its max injector level, the way a NERO injector raises it one level at a time.
Change MaxInjector(Stat stat);

struct Save {
    Outcome outcome;
    // Why the game refused, from its own reason enum, such as "enemies nearby". Empty when unknown.
    std::string reason;
};

// Game thread. Saves through the game's own quick save once the game says it is safe.
Save SaveNow();

}
