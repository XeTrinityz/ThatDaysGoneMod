#pragma once

#include "game/places.h"
#include "sdk/ue.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tdgm::game::places_story {

// One marker the Places list is about to show.
struct Candidate {
    std::string_view name;
    const sdk::ue::UObject* component;
    sdk::ue::FVector at;
    places::Kind kind;
    // From a bucket of job markers.
    bool job;
};

struct Story {
    // A job marker on a place the list shows under its own name. The place takes its storyline instead.
    bool drop = false;
    // A story marker or job giver for a job the journal files under no storyline. Listed as places::Kind::CampJob.
    bool campJob = false;
    // As in places::Marker.
    std::string storyline;
    std::size_t order = 0;
};

// Game thread. The storyline of each candidate, the one the game files its job or mission under. A story marker or job
// giver finds its job or mission through the pointers on its actor, any marker by its name when that fails, and a
// leftover job marker takes the tracked job. A giver counts only with a job in progress. Logs how each story marker and
// job giver was placed when log is set.
std::vector<Story> Group(std::span<const Candidate> candidates, bool log);

}
