#pragma once

namespace tdgm::game::camera_free {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingFreeCam();
const char* MissingPhotoMode();
const char* MissingFreeCamSpeed();

// Game thread. On flies the game's debug camera with the move and look controls while the player stands still, and
// blocks every other input so he cannot fight. Off lifts the block and steps the game's own switch back to the normal
// camera, which gives the player their movement back. climb is 1 to rise, -1 to sink and 0 to hold height. Call it
// every frame while on. Off lets go of the climb.
bool SetFreeCam(bool on, int climb);

// Game thread. scale multiplies the free camera's flying speed, so 1 puts the game's own back.
bool SetFreeCamSpeed(float scale);

// Game thread. Opens photo mode, even where a mission has turned it off, as long as the game's other checks pass.
// Closes it again when the menu opened it. Null when it acted, else why it could not.
const char* TogglePhotoMode();

}
