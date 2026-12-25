#pragma once

#include "sdk/ue.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tdgm::game::storylines {

// One storyline of the journal, such as World's End.
struct Storyline {
    // Empty when the game gives none. Such a storyline gets no places.
    std::string title;
    // Jobs and missions the game counts as done, completed or failed, out of all of them. The journal shows the
    // share as a percent.
    std::int32_t done = 0;
    std::int32_t total = 0;
};

struct Book {
    // In the game's order, from EStoryLines 1. Entry 0, Uncategorized, is left out as the game does.
    std::vector<Storyline> lines;

    // The job or mission this place is named after. A job's map marker carries the job's name, alone or with its
    // objective after it, as in "Crazy Willie's Infestation: Clear all nests". Null for none. Good until the next Read.
    const sdk::ue::UObject* ItemNamed(std::string_view placeName) const;

    // The entry of lines for an EStoryLines value. Empty for Uncategorized and for values past the end.
    std::optional<std::size_t> LineOf(std::uint8_t storyline) const;

    // Lower case names of every job and mission in a storyline's list, to the first one with that name.
    std::unordered_map<std::string, const sdk::ue::UObject*> byName;
};

// How the game files a job or mission.
struct Filing {
    // EStoryLines. The journal lists the job or mission under this storyline. 0 is Uncategorized, as for camp jobs.
    std::uint8_t primary = 0;
    // EMissionStates. 2 is active and 3 paused.
    std::uint8_t state = 0;
};

// Lower case with the trailing full stop and spaces gone, so a map label and a journal name compare equal.
std::string Key(std::string_view text);

// Game thread. The storylines as the journal works them out. Names are read once per world, counts on each call.
// Empty before the world is loaded, or when something it needs is missing, which is logged once.
Book Read();

// Game thread, after a Read that found the storylines. How a live job or mission is filed. Empty for any other object.
std::optional<Filing> FilingOf(const sdk::ue::UObject* object);

// Game thread. A job or mission's name, for the log.
std::string NameOf(const sdk::ue::UObject* object);

}
