#pragma once

#include "sdk/ue.h"

#include <optional>

namespace tdgm::game::objective {

// The marker the HUD shows with a distance for what you are tracking.
struct Target {
    sdk::ue::FVector at;
    // The actor that carries the marker. It can be attached to another actor, such as your bike.
    sdk::ue::UObject* actor;
    // From a step of a story mission in progress, not a job marker or the start of a mission.
    bool mission;
};

// Null when mission objectives can be read in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. Where the tracked objective's HUD marker is right now. It is read again on each call, since an
// objective can follow a moving actor. Ties go to the one closest to near. Empty when none is shown.
std::optional<Target> Current(const sdk::ue::FVector& near);

// Game thread. True when the map marker component belongs to a story mission objective.
bool OwnedByObjective(const sdk::ue::UObject* component);

}
