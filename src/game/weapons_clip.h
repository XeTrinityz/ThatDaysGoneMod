#pragma once

namespace tdgm::game::weapons_clip {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingInfiniteClip();

// Game thread, every frame while on. Acts on the gun in the player's hands. Keeps its clip count at the clip size,
// sets the endless clip flag on the live config and stops the looping fire sound from writing its round count back
// into the clip. Off rebuilds every gun it touched and lets the sound write the count again.
bool SetInfiniteClip(bool on);

}
