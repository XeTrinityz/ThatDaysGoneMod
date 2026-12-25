#pragma once

namespace tdgm::game::bike_noise {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingSilent();

// Game thread, every frame while on. The bike only makes noise for the AI while its speed is at or past its noise
// threshold, so on lifts that threshold out of reach. The engine sound you hear is not touched. Off puts back what the
// bike had. True while there is no bike yet, as there is nothing to do.
bool SetSilent(bool on);

}
