#pragma once

#include "game/readout.h"

#include <optional>

namespace tdgm::game::player {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingStamina();
const char* MissingFocus();
const char* MissingGodMode();
const char* MissingHalfDamage();
const char* MissingSilentFootsteps();
const char* MissingHeal();
const char* MissingNoFallDamage();

// Game thread. Each returns false when it could not act, for example before the player is spawned.
bool FillStamina();
bool FillFocus();
// Clears the pawn's can be damaged flag and puts back what it found when turned off. It also breaks out of grabs,
// and lets a grab kill that already started finish, since the pawn would wait for it forever.
bool SetGodMode(bool on);
bool SetHalfDamage(bool on);
bool SetSilentFootsteps(bool on);
// Fills the pawn's health, and the attribute set's when it is not full. Logs both before and after.
bool Heal();
// Takes away share of the health bar the HUD shows. It stops at 1, so it never kills.
bool Hurt(float share);
// Game thread. A cheap read for the menu, with no logging. The pawn's health out of its max. Empty before the player
// is spawned.
std::optional<readout::Value> Health();
// Clears both fall damage flags on the pawn and puts back what it found when turned off.
bool SetNoFallDamage(bool on);

}
