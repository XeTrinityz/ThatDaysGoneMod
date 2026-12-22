#pragma once

namespace tdgm::game::map_reveal {

// Null when everything the reveal needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Clears the fog over the whole map, a few rows each frame. The fog is part of the save, so this lasts
// once the game saves. Markers keep their own state, so places already finished stay off the map. Returns why it
// could not start, or null.
const char* Reveal();

}
