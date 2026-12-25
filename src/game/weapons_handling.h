#pragma once

namespace tdgm::game::weapons_handling {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingNoRecoil();
const char* MissingNoSpread();

// Game thread, every frame while on. Each acts on the gun in the player's hands. No recoil and no spread zero the base
// config and the parts that bring their own copy, rebuild, and off puts every value back. No spread also sets the max
// crosshair size to the min size the same way.
bool SetNoRecoil(bool on);
bool SetNoSpread(bool on);

}
