#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace tdgm::game::world_rules {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingQuietRoads();
const char* MissingDifficulty();

// Display names of the difficulties, easiest first, in the order SetDifficulty takes them.
std::span<const std::string_view> DifficultyLabels();

// Game thread. Each returns false or empty when it could not act, for example before a save is loaded.
// On pauses the ambient events and unloads the running ones. Off lets them run again, unless the game had them
// paused itself.
bool SetQuietRoads(bool on);
// An index into DifficultyLabels. The game keeps the difficulty in the save.
std::optional<std::size_t> Difficulty();
bool SetDifficulty(std::size_t index);

}
