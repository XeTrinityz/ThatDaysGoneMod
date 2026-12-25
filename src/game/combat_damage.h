#pragma once

namespace tdgm::game::combat_damage {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingDamageScale();

// Game thread, every frame while the scale is not 1. Hits the player lands on a hostile pawn near them do this many
// times the damage, through the pawn's own TakeDamage. Allies, the player and horde members are left alone. 1 stops
// scaling. The hook stays in place until shutdown and passes every hit through unchanged.
bool SetDamageScale(float scale);

}
