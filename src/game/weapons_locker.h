#pragma once

#include "game/progress.h"
#include "game/readout.h"
#include "sdk/ue.h"

#include <optional>
#include <unordered_set>

// The camp gun locker. Everything here saves for good.
namespace tdgm::game::weapons_locker {

// Null when everything the unlock needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingUnlock();

// Game thread. Puts every gun a player can own (names::kPlayerGuns) into the locker, the way a camp merchant buy does,
// with no credits or trust. Guns already in the locker or in your hands are left alone. Any other gun in the locker,
// such as a test gun an earlier build added, is taken out. Logs every weapon it adds or takes out.
progress::Change UnlockAll();

// Game thread. Guns in the locker or in your hands, out of all the unlock covers.
std::optional<readout::Value> Owned();

// Game thread. Every weapon item in the locker. Empty before the save is loaded.
std::optional<std::unordered_set<const sdk::ue::UObject*>> Contents();
// Game thread. One gun into or out of the locker. The game skips a gun already there, or not there.
bool Add(sdk::ue::UObject* gun);
bool Remove(sdk::ue::UObject* gun);

}
