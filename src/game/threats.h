#pragma once

#include "sdk/ue.h"

#include <string_view>

namespace tdgm::game::threats {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingNoAmbushes();

// Game thread. Returns false when it could not act yet, for example before the world is loaded.
// On blocks the ambush events. Off clears the game's blacklist of ambient events.
bool SetNoAmbushes(bool on);

// Shared with threats_stealth and threats_kill.

// Game thread. The live instance of the class, cached in cached and found again once it dies. Null until a save is
// loaded.
sdk::ue::UObject* Live(sdk::ue::UObject*& cached, std::string_view className);

bool IsPropertyOf(const sdk::ue::UProperty* property, std::string_view propertyClass);

}
