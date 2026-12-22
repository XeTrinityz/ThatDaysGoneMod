#pragma once

namespace tdgm::game::weapons_durability {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingInfiniteDurability();

// Game thread, every frame while on. Acts on the weapon in the player's hands. A melee weapon loses nothing per hit,
// and a gun is kept at full. Off writes back what each melee weapon lost per hit.
bool SetInfiniteDurability(bool on);

}
