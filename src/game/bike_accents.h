#pragma once

#include "sdk/ue.h"

#include <string>
#include <string_view>
#include <vector>

// The mechanic's custom accents. They are tank art that goes on the decal slot. No mechanic lists them in stock, so
// they are found among the item manager's parts. The frame paints no mechanic sells come along too.
namespace tdgm::game::bike_accents {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

struct Row {
    std::string key;
    std::string label;
    // "Custom Accents" or "Frame Paint".
    const char* heading = "";
    // Fitted, Owned or Locked.
    const char* state = "";
};

// Game thread. Every accent, sorted by heading, then name. The list is read once per loaded save and kept.
std::vector<Row> Rows();

// Game thread. The tag of every accent, for the unlock all row. Empty until the save is loaded.
std::vector<sdk::ue::FName> Tags();

// Game thread. Unlocks the accent and puts it on the bike. Null when it did, else why not.
const char* Fit(std::string_view key);

}
