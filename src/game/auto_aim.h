#pragma once

namespace tdgm::game::auto_aim {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread, on the feature's tick. While a gun is aimed on foot, takes the enemy nearest the crosshair and keeps it.
// Degrees is how far off the crosshair an enemy may be.
void Update(float degrees);

// Game thread, every frame. Holds the view on the head of the enemy taken. Ticks alone are too slow for a runner.
void Frame();

// Game thread. Lets go of the enemy.
void Stop();

}
