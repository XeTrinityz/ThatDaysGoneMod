#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tdgm::game::places {

// The kinds of map marker the Places list shows, in the order it shows them.
enum class Kind : std::uint8_t {
    // Job and story starts.
    Story,
    // People who hand out jobs, such as a camp leader.
    JobGiver,
    // Story markers and givers of jobs the journal files under no storyline.
    CampJob,
    Camp,
    // Safehouses and camp sites, the fast travel spots.
    Safehouse,
    Checkpoint,
    ResearchSite,
    Infestation,
    AmbushCamp,
    Bunker,
    // The map only holds the historical markers and fuel near the player.
    HistoricalMarker,
    Fuel,
};

struct Marker {
    // Stable while the marker lives. Unique within one call to Markers.
    std::string key;
    // The name the map shows. Empty when the game gives none.
    std::string name;
    Kind kind;
    // From the player.
    float metres;
    // The journal storyline it belongs to, as "World's End 8%". Empty for none.
    std::string storyline;
    // The storyline's place in the game's order.
    std::size_t storylineOrder = 0;
};

// Null when everything the list needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Every marker of the kinds above that the map shows, unsorted. Markers the game hides and nameless ones
// are left out, and so is a job marker on a place that is listed under its own name. Empty when the marker manager
// or the player is not there.
std::vector<Marker> Markers();

// Game thread. Goes to the marker with this key from the last call to Markers. Returns why it could not, or null.
const char* Go(std::string_view key, bool bringBike);

}
