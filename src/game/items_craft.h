#pragma once

// Free crafting. Two hooks: the count every recipe check reads for a requirement, and the one place scrap is added
// or removed.
namespace tdgm::game::items_craft {

// Null when everything free crafting needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingFreeCrafting();

// Game thread. On, every frame: each recipe reads as having what it needs, scrap a repair removes is put straight
// back, and materials a craft uses come back a moment later. Off: the game's own costs again. Returns false when the
// hooks could not be made.
bool SetFreeCrafting(bool on);

}
