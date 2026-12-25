#pragma once

#include "game/readout.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace tdgm::game::camps {

enum class Outcome {
    Done,
    // No faction manager yet, for example on the title screen.
    NotLoaded,
    NoCamp,
    // The game refused a call. The log says which.
    Failed,
    // The call ran but the value did not move, because the camp is already at the game's cap.
    AtMax,
};

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingCamps();
const char* MissingCredits();
const char* MissingTrust();
const char* MissingMaxTrust();

// Display names of the camps. Every camp argument below is an index into this list.
std::span<const std::string_view> Labels();

// Game thread. Each logs the camp's credits and trust before and after. These change the save for good.
Outcome AddCredits(std::size_t camp, int credits);
Outcome AddTrust(std::size_t camp, int trust);
Outcome MaxTrust(std::size_t camp);
Outcome MaxTrustEverywhere();

// Game thread. Cheap reads for the menu, with no logging. Empty when the camp cannot be read yet.
std::optional<readout::Value> Credits(std::size_t camp);
// The camp's trust, with full trust as the max.
std::optional<readout::Value> Trust(std::size_t camp);
// How many camps are at full trust, out of all of them.
std::optional<readout::Value> AtFullTrust();

}
