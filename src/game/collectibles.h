#pragma once

#include "game/progress.h"
#include "game/readout.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string_view>

namespace tdgm::game::collectibles {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingCollect();

// Display names of the collectible kinds. Every kind argument below is an index into this list.
std::span<const std::string_view> KindLabels();

// Game thread. Marks every collectible of the kind as found, the same flag picking one up sets. It gives no XP. This
// changes the save for good and logs what it changed. The count is how many it collected.
progress::Change CollectAll(std::size_t kind);

// Game thread. Found out of all of the kind, counted over the same list Collect All uses. Empty before the world is
// loaded.
std::optional<readout::Value> Collected(std::size_t kind);

}
