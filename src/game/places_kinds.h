#pragma once

#include "game/places.h"
#include "sdk/ue.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace tdgm::game::places_kinds {

// One bucket of the marker manager that Places reads.
struct Bucket {
    // The EMiniMapLocation entry, also used in keys and the log.
    std::string_view entry;
    std::uint8_t value;
    places::Kind kind;
    // Set for buckets where the game gives one name to every marker. They are named after the closest named place.
    std::string_view generic;
    // Set for the buckets of job markers. Their name is the job and their description the objective.
    bool job;
};

// Game thread. The buckets with their values read from the game. Empty until the marker component class is loaded.
std::span<const Bucket> Buckets();

// Game thread. What the marker really is. The game files some markers in another kind's bucket, such as ambush camps
// with the safehouses. The map card type the component asks for says what it is. The bucket's kind otherwise.
places::Kind KindOf(const Bucket& bucket, const sdk::ue::UObject* component);

// Game thread. Where fast travel puts the player at the marker with this component. Markers float above the ground,
// so this is the better place to land. Empty with the reason when there is none.
std::optional<sdk::ue::FVector> FastTravelSpot(const sdk::ue::UObject* component, const sdk::ue::FVector& marker,
                                               const char*& why);

// Game thread. The map card type and the owner's class, for the log.
std::string Describe(const sdk::ue::UObject* component);

// The kind's name, for the log.
std::string_view KindName(places::Kind kind);

}
