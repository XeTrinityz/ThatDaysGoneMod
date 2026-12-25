#pragma once

#include "game/readout.h"
#include "sdk/ue.h"

#include <optional>

namespace tdgm::game::bike {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingInfiniteFuel();
const char* MissingRefuel();
const char* MissingRepair();
const char* MissingDamageToggle();
const char* MissingSummon();
const char* MissingInfiniteNitrous();
const char* MissingStayOnBike();

// Game thread. Each returns false when it could not act, for example when there is no bike yet.
bool SetInfiniteFuel(bool on);
bool Refuel();
bool Repair();
// False keeps damage off and is called every frame while No Bike Damage is on. True puts back the game's setting.
bool SetDamageEnabled(bool enabled);
// Puts your bike on the ground beside you, facing your way. Does nothing while you ride it.
bool Summon();
// Tops up the nitrous reserve. False while you are not on a bike.
bool FillNitrous();
// On, crashes do not throw you off. Off puts back what the game had.
bool SetStayOnBike(bool on);

// Game thread. The movement component of the vehicle you ride, or null.
sdk::ue::UObject* RideMovement();

// Game thread. Cheap reads for the menu, with no logging. Empty when there is no bike yet.
// How full the tank is, in percent.
std::optional<readout::Value> Fuel();
// The bike's health out of its max.
std::optional<readout::Value> Health();

}
