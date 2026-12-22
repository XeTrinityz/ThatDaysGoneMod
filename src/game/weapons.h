#pragma once

namespace tdgm::game::weapons {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingInfiniteAmmo();
const char* MissingSilentWeapons();
const char* MissingInfiniteSuppressor();

// Game thread, every frame while on. Finds the player's guns and bows a slice of the object table at a time and gives
// each new one infinite ammo, and keeps the player's ammo count for the gun in hand full. Off puts back the flag on
// every weapon it changed. Ammo it added stays.
bool SetInfiniteAmmo(bool on);

// Game thread, every frame while on. Each acts on the gun in the player's hands. Silent weapons zeroes how loud each
// new gun is to the AI and off puts every one back. Infinite suppressor keeps the suppressor's uses full and has
// nothing to put back.
bool SetSilentWeapons(bool on);
bool SetInfiniteSuppressor(bool on);

}
