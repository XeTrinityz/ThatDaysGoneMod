#include "game/places_story.h"

#include "xt/core/log.h"
#include "game/places_jobs.h"
#include "game/places_kinds.h"
#include "game/storylines.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <cmath>
#include <format>
#include <optional>
#include <unordered_map>

namespace tdgm::game::places_story {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// A job marker further than this from a place with its name is somewhere else. Centimetres.
constexpr float kSamePlace = 10000.0f;

// EMissionStates of a job in progress.
constexpr std::uint8_t kActive = 2;
constexpr std::uint8_t kPaused = 3;

// The offsets of an actor class's object fields, any of which can point at the job or mission the actor belongs to.
struct Fields {
    sdk::ue::FName name;
    std::vector<std::size_t> offsets;
};

// Game thread only. A class is checked by name too, in case its address is reused after it unloads.
std::unordered_map<const UObject*, Fields> fieldsOf;

const std::vector<std::size_t>& FieldsOf(const UObject* type)
{
    Fields& fields = fieldsOf[type];
    const sdk::ue::FName name = sdk::ue::NameOf(type);
    if (fields.name.index == name.index && fields.name.number == name.number && !fields.offsets.empty()) {
        return fields.offsets;
    }
    fields = {name, {}};
    for (const UObject* each = type; each; each = sdk::ue::SuperOf(each)) {
        for (const UObject* field = sdk::ue::ChildrenOf(each); field; field = sdk::ue::NextOf(field)) {
            if (sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), names::kObjectProperty)) {
                fields.offsets.push_back(static_cast<std::size_t>(sdk::ue::OffsetOf(field)));
            }
        }
    }
    return fields.offsets;
}

// The job or mission the marker's actor points at. A job marker holds its job, a mission start or step its mission,
// and a job giver the job it hands out.
const UObject* Owned(const UObject* component)
{
    const UObject* owner = sdk::engine::IsLive(component) ? sdk::ue::OuterOf(component) : nullptr;
    if (!sdk::engine::IsLive(owner)) {
        return nullptr;
    }
    const UObject* type = sdk::ue::ClassOf(owner);
    const auto size = static_cast<std::size_t>(sdk::ue::PropertiesSizeOf(type));
    for (const std::size_t at : FieldsOf(type)) {
        if (at + sizeof(UObject*) > size) {
            continue;
        }
        const auto* value = sdk::ue::Read<const UObject*>(owner, at);
        if (value && storylines::FilingOf(value)) {
            return value;
        }
    }
    return nullptr;
}

bool IsStory(places::Kind kind)
{
    return kind == places::Kind::Story || kind == places::Kind::JobGiver;
}

// The job or mission the candidate belongs to, and how it was found for the log.
const UObject* Find(const Candidate& candidate, const storylines::Book& book, const char*& how)
{
    if (IsStory(candidate.kind)) {
        if (const UObject* item = Owned(candidate.component)) {
            how = "by job";
            return item;
        }
    }
    if (const UObject* item = book.ItemNamed(candidate.name)) {
        how = "by name";
        return item;
    }
    // The next step of a tracked job can carry no job of its own, such as a return to camp. Its marker does not always
    // have focus, so any Story job marker left over takes the tracked job.
    if (candidate.job && candidate.kind == places::Kind::Story) {
        how = "by tracked job";
        return places_jobs::TrackedJob();
    }
    return nullptr;
}

// The part of a job marker's label before its objective.
std::string Title(std::string_view name)
{
    return storylines::Key(name.substr(0, name.find(':')));
}

// "Chemult Community College NERO Checkpoint" is the same as itself, or a name one word shorter or longer.
bool SameName(const std::string& a, const std::string& b)
{
    return !a.empty() && !b.empty() && (a == b || a.starts_with(b + ' ') || b.starts_with(a + ' '));
}

// "World's End 8%", as the journal shows it.
std::string Heading(const storylines::Storyline& line)
{
    return line.total > 0 ? std::format("{} {}%", line.title, std::lround(100.0 * line.done / line.total))
                          : line.title;
}

}

std::vector<Story> Group(std::span<const Candidate> candidates, bool log)
{
    std::vector<Story> stories(candidates.size());
    const storylines::Book book = storylines::Read();
    if (book.lines.empty()) {
        return stories;
    }
    std::vector<const UObject*> item(candidates.size());
    std::vector<std::optional<storylines::Filing>> filing(candidates.size());
    std::vector<std::optional<std::size_t>> line(candidates.size());
    std::vector<const char*> how(candidates.size(), "by nothing");
    std::vector<std::string> titles(candidates.size());
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        item[i] = Find(candidates[i], book, how[i]);
        filing[i] = storylines::FilingOf(item[i]);
        // A giver goes with the job it has in progress. One with none stays a giver.
        if (filing[i] && candidates[i].kind == places::Kind::JobGiver && filing[i]->state != kActive &&
            filing[i]->state != kPaused) {
            filing[i].reset();
            how[i] = "with no job in progress";
        }
        if (filing[i]) {
            line[i] = book.LineOf(filing[i]->primary);
            // The journal files camp jobs under no storyline.
            stories[i].campJob = !line[i] && IsStory(candidates[i].kind);
        }
        titles[i] = Title(candidates[i].name);
    }
    // An infestation or NERO checkpoint with an open job has a job marker on it too. One row is kept, the place.
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (!candidates[i].job) {
            continue;
        }
        std::optional<std::size_t> place;
        float closest = kSamePlace * kSamePlace;
        for (std::size_t j = 0; j < candidates.size(); ++j) {
            if (candidates[j].job || IsStory(candidates[j].kind) || !SameName(titles[i], titles[j])) {
                continue;
            }
            const float dx = candidates[j].at.x - candidates[i].at.x;
            const float dy = candidates[j].at.y - candidates[i].at.y;
            if (dx * dx + dy * dy <= closest) {
                closest = dx * dx + dy * dy;
                place = j;
            }
        }
        if (!place) {
            continue;
        }
        stories[i].drop = true;
        if (filing[i]) {
            line[*place] = line[i];
        }
        if (log) {
            xt::log::Info("places: job marker {} is the place {}", candidates[i].name, candidates[*place].name);
        }
    }
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (line[i] && !stories[i].drop) {
            stories[i].storyline = Heading(book.lines[*line[i]]);
            stories[i].order = *line[i];
        }
        if (!log || !IsStory(candidates[i].kind) || stories[i].drop) {
            continue;
        }
        std::string heading = stories[i].storyline;
        if (heading.empty()) {
            heading = stories[i].campJob ? "Camp Jobs" : std::string(places_kinds::KindName(candidates[i].kind));
        }
        xt::log::Info("places: story marker {}, job {}, PrimaryStoryLine {} {}, under {}, {}", candidates[i].name,
                        filing[i] ? storylines::NameOf(item[i]) : std::string("none"),
                        filing[i] ? filing[i]->primary : 0,
                        line[i] ? book.lines[*line[i]].title : std::string("Uncategorized"), heading, how[i]);
    }
    return stories;
}

}
