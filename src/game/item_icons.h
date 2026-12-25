#pragma once

#include "sdk/ue.h"

// The game's own menu icon for an inventory item, as a handle the menu can draw.
namespace tdgm::game::item_icons {

// Null when icons can be read in this game build. Otherwise the reason, for the menu.
const char* Missing();

struct Picture {
    // An AddRef'd D3D11 shader resource view, kept for the run. Null while the texture loads, and for good once the
    // item has shown no icon for a while.
    void* view = nullptr;
    // Width over height. 1 until the view is ready.
    float aspect = 1.0f;
    // True while there is no view yet and the item is still being asked for one.
    bool waiting = false;
};

// Game thread. The item's icon. The game loads it in the background the first time, so a long list fills in over a
// few refreshes.
Picture Icon(sdk::ue::UObject* item);

}
