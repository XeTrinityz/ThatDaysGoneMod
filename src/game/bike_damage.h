#pragma once

#include "sdk/ue.h"

namespace tdgm::game::bike_damage {

// Null when everything No Bike Damage needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread, every frame while No Bike Damage is on, with the bike's damage part. Turns its damage off again
// whenever the game turns it on, and puts back any health a blueprint takes. False while there is no part yet.
bool Hold(sdk::ue::UObject* part);
// Game thread. Puts back the game's own damage setting on the held part, or on this one when the held part is gone.
bool Release(sdk::ue::UObject* part);

}
