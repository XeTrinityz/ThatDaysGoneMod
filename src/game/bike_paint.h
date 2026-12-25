#pragma once

#include "game/bike_parts_shop.h"
#include "sdk/ue.h"

#include <optional>
#include <vector>

// Paints, frame paints and tank decals. InventoryBikePartStorage keeps the unlocked ones as tags and one fitted tag
// per paint slot. They are not parts, so the part storage's add and equip refuse them.
namespace tdgm::game::bike_paint {

// Null when everything the paint rows need exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Every unlocked paint tag. Empty when it cannot be read.
std::optional<std::vector<sdk::ue::FName>> Unlocked(const sdk::ue::UObject* storage);

// Game thread. The paint fitted on the slot, as the save keeps it.
std::optional<sdk::ue::FName> Fitted(const sdk::ue::UObject* storage, bike_parts_shop::Skin skin);

// Game thread. The game's own UnlockSkin. True when it was not unlocked before.
bool Unlock(sdk::ue::UObject* storage, sdk::ue::FName tag);

// Game thread. Fits the paint on its slot and paints the bike. False when the slot is unknown or the call failed.
bool Apply(sdk::ue::UObject* storage, sdk::ue::FName tag, bike_parts_shop::Skin skin);

}
