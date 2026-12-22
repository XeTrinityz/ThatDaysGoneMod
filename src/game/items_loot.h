#pragma once

#include "sdk/ue.h"

#include <optional>
#include <vector>

// Meds and crafting materials, which live in the loot storage.
namespace tdgm::game::items_loot {

// Null when everything the refill needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingMeds();
const char* MissingMaterials();

// Game thread. The items each refill below fills. Empty when a lookup failed.
std::optional<std::vector<sdk::ue::UObject*>> MedItems(sdk::ue::UObject* inventory);
std::optional<std::vector<sdk::ue::UObject*>> MaterialItems(sdk::ue::UObject* inventory);

// Game thread. Each tops every item of its kind up to the carry limit and returns how many it raised, or empty
// when a lookup failed.
std::optional<int> RefillMeds(sdk::ue::UObject* inventory);
std::optional<int> RefillMaterials(sdk::ue::UObject* inventory);

}
