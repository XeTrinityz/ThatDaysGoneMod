#pragma once

#include "sdk/ue.h"

#include <optional>
#include <string_view>
#include <unordered_set>

// The parts you own and have fitted, as the player's InventoryBikePartStorage keeps them.
namespace tdgm::game::bike_parts_own {

// Null when everything here exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. The player's part storage, or null.
sdk::ue::UObject* Storage();

// Game thread. The items of every part you own. The storage keeps them natively, one list per part slot.
std::unordered_set<const sdk::ue::UObject*> Owned(const sdk::ue::UObject* storage);
// Game thread. The items of every part fitted to the bike.
std::unordered_set<const sdk::ue::UObject*> Fitted(const sdk::ue::UObject* storage);

// Game thread. The storage's own add, as New Game Plus uses. True when the part was not owned before.
bool Add(sdk::ue::UObject* storage, sdk::ue::UObject* item);
// Game thread. The storage's own equip, as the mechanic uses. True when it fitted the part.
bool Equip(sdk::ue::UObject* storage, sdk::ue::UObject* item, sdk::ue::UObject* bike);

// Game thread. EquipDefaultParts fits the first part you got in each slot and the standard paint, then
// ApplyToVehicle shows it all on the bike.
bool EquipDefaults(sdk::ue::UObject* storage, sdk::ue::UObject* bike);

}
