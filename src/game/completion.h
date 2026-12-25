#pragma once

#include "game/readout.h"
#include "sdk/ue.h"

#include <optional>
#include <string_view>
#include <vector>

namespace tdgm::game::completion {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingCounts();

// Game thread. The game mode, which holds the per kind lists of places. Null before the world is loaded.
sdk::ue::UObject* GameMode();

// Game thread. Every tag of one BendRegionsData tag list, such as NeroRecorderCollectibles, across all regions.
// Empty before the world is loaded or when a list cannot be read.
std::optional<std::vector<sdk::ue::FName>> RegionTags(std::string_view list);

// Game thread. Cheap reads for the menu, with no logging. Done out of all of them, by the game's own count. Empty
// before the world is loaded.
std::optional<readout::Value> Infestations();
std::optional<readout::Value> NeroCheckpoints();
std::optional<readout::Value> AmbushCamps();
std::optional<readout::Value> Hordes();
std::optional<readout::Value> CampJobs();
std::optional<readout::Value> CampsFound();
// The share of everything the map counts that is done, as the game works it out for its region screen.
std::optional<readout::Value> WorldCompletion();
// XP out of what the next level needs.
std::optional<readout::Value> Xp();

}
