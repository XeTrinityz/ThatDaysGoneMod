#pragma once

#include "game/readout.h"
#include "sdk/ue.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace tdgm::game::places_jobs {

// "Bounty Hunter: Return to the Hot Springs Camp", from a job marker's name and description. Only the first line of
// the objective is kept. Either part alone when the other is empty or the same.
std::string Label(std::string title, std::string objective);

// One marker the Places list is about to show.
struct Candidate {
    std::string_view name;
    const sdk::ue::UObject* component;
    // Squared, from the player.
    float distance;
    // From a bucket of job markers.
    bool job;
    bool story;
};

// Game thread. One flag per candidate, false for those to leave out. Story markers with one name are cut to one, a
// mission objective's first, else the closest. A job objective often has several markers, so only the closest with
// each name is kept. A job marker that repeats a story entry is left out, and so is one the job keeps spare. Logs the
// jobs and job markers when log is set.
std::vector<bool> Keep(std::span<const Candidate> candidates, bool log);

// Game thread. The job the player tracks in the journal. Null for none.
const sdk::ue::UObject* TrackedJob();

// Null when the job list can be read in this game build. Otherwise the reason, for the menu.
const char* MissingJobs();

// Game thread. Cheap read for the menu, with no logging. Jobs the game counts as completed, out of every job it knows,
// story, side, horde and camp jobs together. Empty before the world is loaded.
std::optional<readout::Value> JobsDone();

}
