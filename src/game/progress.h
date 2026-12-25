#pragma once

#include "game/readout.h"

#include <optional>

namespace tdgm::game::progress {

enum class Outcome {
    Done,
    // No skill manager or inventory yet, for example on the title screen.
    NotLoaded,
    // Everything was already learned or unlocked.
    Nothing,
    // Nothing was learned, but some skills are still locked.
    Locked,
    // The game refused a call. The log says which.
    Failed,
};

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingSkillPoints();
const char* MissingScrap();
const char* MissingLearnSkills();
const char* MissingRecipes();

// Game thread. Each returns false when it could not act, for example before the player is spawned.
bool AddSkillPoints(int points);
// Adds as much scrap as the game lets the player carry.
bool FillScrap();
// Removes all scrap through the game's own adjust. Returns how much it removed, or empty when it could not act.
std::optional<int> EmptyScrap();

// Game thread. Cheap reads for the menu, with no logging. Empty before the player is spawned.
std::optional<readout::Value> SkillPoints();
std::optional<readout::Value> Scrap();

// What a change to the save did, and how many skills or recipes it changed.
struct Change {
    Outcome outcome;
    int count = 0;
};

// Game thread. These change the save for good and log what they changed.
// Buys every skill the menu would sell, the way the menu does, and gives the player's unspent points back after.
Change LearnAllSkills();
// Marks every crafting recipe as discovered, the same flag finding a recipe in the world sets.
Change UnlockAllRecipes();

}
