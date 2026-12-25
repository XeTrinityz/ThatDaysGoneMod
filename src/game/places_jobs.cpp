#include "game/places_jobs.h"

#include "xt/core/log.h"
#include "game/objective.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <unordered_map>
#include <unordered_set>

namespace tdgm::game::places_jobs {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Caps on counts read from game memory, well above what the game holds. A larger count means a bad read.
constexpr std::int32_t kMaxJobs = 4096;
constexpr std::int32_t kMaxMarkersPerJob = 256;

// EMissionStates. The game's own list of active jobs takes those that are active or paused.
constexpr std::uint8_t kJobActive = 2;
constexpr std::uint8_t kJobPaused = 3;
constexpr std::uint8_t kJobCompleted = 4;

// A missed job manager is looked for at most once a second, since a miss walks the object table.
constexpr auto kRetry = std::chrono::seconds(1);

// Game thread only.
UObject* jobManager = nullptr;
std::chrono::steady_clock::time_point nextSearch;

UObject* JobManager()
{
    if (sdk::engine::IsLive(jobManager)) {
        return jobManager;
    }
    jobManager = nullptr;
    const auto now = std::chrono::steady_clock::now();
    if (now < nextSearch) {
        return nullptr;
    }
    nextSearch = now + kRetry;
    // GetBendJobManager is static, so it is called on the class default object.
    UObject* found = sdk::call::CallGetter(
        sdk::reflect::DefaultObject(sdk::reflect::FindClass(names::kBendGameplayStatics)), names::kGetBendJobManager);
    if (sdk::engine::IsLive(found)) {
        jobManager = found;
    }
    return jobManager;
}

// Every job the game knows, and where each keeps its state.
struct Jobs {
    sdk::reflect::ArrayView list;
    std::size_t stateAt;
};

std::optional<Jobs> ReadJobs()
{
    const std::array state{names::kJobCurrentState};
    const auto stateAt =
        sdk::reflect::PathOffset(sdk::reflect::FindClass(names::kJobClassInfo), state, names::kByteProperty);
    const auto list = sdk::reflect::ReadArray(JobManager(), names::kJobRefsInOrder);
    if (!stateAt || !list || !list->holdsObjects || list->count > kMaxJobs) {
        return std::nullopt;
    }
    return Jobs{*list, *stateAt};
}

// The marker actors of the jobs on the go.
struct Owners {
    std::int32_t jobs = 0;
    // Active jobs whose script is spawned.
    std::int32_t scripts = 0;
    // The job each marker actor belongs to, by its slot in the active list.
    std::unordered_map<const UObject*, std::int32_t> jobOf;
    // Marker actors a job keeps spare for later objectives.
    std::unordered_set<const UObject*> spare;
};

std::vector<const UObject*> Actors(const UObject* script, std::string_view property)
{
    std::vector<const UObject*> actors;
    const auto array = sdk::reflect::ReadArray(script, property);
    if (!array || !array->holdsObjects || array->count > kMaxMarkersPerJob) {
        return actors;
    }
    for (std::int32_t i = 0; i < array->count; ++i) {
        if (const UObject* actor = array->ObjectAt(i); sdk::engine::IsLive(actor)) {
            actors.push_back(actor);
        }
    }
    return actors;
}

// Each active job's script spawns the actors that carry its map markers.
Owners ReadOwners()
{
    Owners owners;
    const auto jobs = ReadJobs();
    if (!jobs) {
        return owners;
    }
    // The game's own GetAllActiveJobDatas picks active jobs by state from the full list, so this does the same.
    for (std::int32_t i = 0; i < jobs->list.count; ++i) {
        const UObject* job = jobs->list.ObjectAt(i);
        if (!sdk::engine::IsLive(job)) {
            continue;
        }
        const auto state = sdk::ue::Read<std::uint8_t>(job, jobs->stateAt);
        if (state != kJobActive && state != kJobPaused) {
            continue;
        }
        ++owners.jobs;
        const UObject* script = sdk::reflect::ReadObject(job, names::kJobScriptReference);
        if (!sdk::engine::IsLive(script)) {
            continue;
        }
        ++owners.scripts;
        for (const UObject* actor : Actors(script, names::kAllMiniMapActors)) {
            owners.jobOf.try_emplace(actor, i);
        }
        for (const UObject* actor : Actors(script, names::kMiniMapActorsNotInUse)) {
            owners.spare.insert(actor);
        }
    }
    return owners;
}

const UObject* OwnerOf(const UObject* component)
{
    return sdk::engine::IsLive(component) ? sdk::ue::OuterOf(component) : nullptr;
}

// A job marker named after a story entry, alone or with an objective after it.
bool Repeats(std::string_view name, std::span<const std::string_view> story)
{
    for (std::string_view entry : story) {
        if (name == entry || (name.starts_with(entry) && name.substr(entry.size()).starts_with(": "))) {
            return true;
        }
    }
    return false;
}

void LogJobs(std::span<const Candidate> candidates, const std::vector<bool>& keep, const Owners& owners,
             std::int32_t spare, std::int32_t repeats)
{
    std::unordered_set<std::int32_t> shown;
    std::int32_t listed = 0;
    std::int32_t loose = 0;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        if (!candidates[i].job || !keep[i]) {
            continue;
        }
        ++listed;
        const auto job = owners.jobOf.find(OwnerOf(candidates[i].component));
        if (job == owners.jobOf.end()) {
            ++loose;
        } else {
            shown.insert(job->second);
        }
        xt::log::Info("places: job marker {}{}", candidates[i].name,
                        job == owners.jobOf.end() ? ", not tied to an active job" : "");
    }
    xt::log::Info("places: {} active jobs, {} with a script, {} of them listed, {} job markers listed, {} not tied "
                    "to a job, {} spare, {} repeat a story entry",
                    owners.jobs, owners.scripts, shown.size(), listed, loose, spare, repeats);
}

}

// True when the objective starts by saying the title again, such as "Return to the Hot Springs Camp to talk to
// Tucker." under the title "Return to the Hot Springs Camp". The objective alone then says it all.
bool Repeats(std::string_view title, std::string_view objective)
{
    const auto trim = [](std::string_view text) {
        while (!text.empty() && (text.back() == '.' || text.back() == ' ')) {
            text.remove_suffix(1);
        }
        return text;
    };
    title = trim(title);
    objective = trim(objective).substr(0, title.size());
    return !title.empty() && std::ranges::equal(title, objective, [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}

std::string Label(std::string title, std::string objective)
{
    // Only the first line of the objective is kept, which says where to go.
    if (const std::size_t end = objective.find_first_of("\r\n"); end != std::string::npos) {
        objective.resize(end);
    }
    if (objective.empty()) {
        return title;
    }
    if (Repeats(title, objective)) {
        return objective;
    }
    if (title.empty()) {
        return objective;
    }
    return std::format("{}: {}", title, objective);
}

namespace {

// Keeps candidate i only if it is the best so far under its name. A preferred one beats one that is not, then the
// closest wins.
void KeepBest(std::span<const Candidate> candidates, const std::vector<bool>& preferred,
              std::unordered_map<std::string_view, std::size_t>& chosen, std::size_t i, std::vector<bool>& keep)
{
    const auto [best, added] = chosen.try_emplace(candidates[i].name, i);
    if (added) {
        return;
    }
    const std::size_t old = best->second;
    const bool better =
        preferred[i] != preferred[old] ? preferred[i] : candidates[i].distance < candidates[old].distance;
    if (better) {
        keep[old] = false;
        best->second = i;
    } else {
        keep[i] = false;
    }
}

}

std::vector<bool> Keep(std::span<const Candidate> candidates, bool log)
{
    std::vector<bool> keep(candidates.size(), true);
    std::vector<std::string_view> story;
    bool anyJob = false;
    for (const Candidate& candidate : candidates) {
        if (candidate.job) {
            anyJob = true;
        } else if (candidate.story) {
            story.push_back(candidate.name);
        }
    }
    // A mission in progress puts a marker on each step and one on its start, all under the mission's name. One is
    // listed, a step first, since Go sends a step to the current objective.
    std::vector<bool> preferred(candidates.size(), false);
    std::unordered_map<std::string_view, std::size_t> chosenStory;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Candidate& candidate = candidates[i];
        if (!candidate.story || candidate.job) {
            continue;
        }
        preferred[i] = objective::OwnedByObjective(candidate.component);
        KeepBest(candidates, preferred, chosenStory, i, keep);
    }
    if (!anyJob && !log) {
        return keep;
    }
    const Owners owners = ReadOwners();
    std::unordered_map<std::string_view, std::size_t> chosen;
    std::int32_t spare = 0;
    std::int32_t repeats = 0;
    for (std::size_t i = 0; i < candidates.size(); ++i) {
        const Candidate& candidate = candidates[i];
        if (!candidate.job) {
            continue;
        }
        if (owners.spare.contains(OwnerOf(candidate.component))) {
            keep[i] = false;
            ++spare;
            continue;
        }
        if (Repeats(candidate.name, story)) {
            keep[i] = false;
            ++repeats;
            continue;
        }
        KeepBest(candidates, preferred, chosen, i, keep);
    }
    if (log) {
        LogJobs(candidates, keep, owners, spare, repeats);
    }
    return keep;
}

const char* MissingJobs()
{
    const std::array state{names::kJobCurrentState};
    const bool found =
        sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kBendGameplayStatics), names::kGetBendJobManager) &&
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendJobManager), names::kJobRefsInOrder) &&
        sdk::reflect::PathOffset(sdk::reflect::FindClass(names::kJobClassInfo), state, names::kByteProperty);
    return found ? nullptr : "Needs BendJobManager.JobRefsInOrder. Not found in this game build.";
}

const UObject* TrackedJob()
{
    const UObject* job = sdk::reflect::ReadObject(JobManager(), names::kCurrentTrackedJob);
    return sdk::engine::IsLive(job) ? job : nullptr;
}

std::optional<readout::Value> JobsDone()
{
    const auto jobs = ReadJobs();
    if (!jobs) {
        return std::nullopt;
    }
    std::int64_t done = 0;
    std::int64_t total = 0;
    for (std::int32_t i = 0; i < jobs->list.count; ++i) {
        const UObject* job = jobs->list.ObjectAt(i);
        if (!sdk::engine::IsLive(job)) {
            continue;
        }
        ++total;
        if (sdk::ue::Read<std::uint8_t>(job, jobs->stateAt) == kJobCompleted) {
            ++done;
        }
    }
    if (total <= 0) {
        return std::nullopt;
    }
    return readout::Value{done, total};
}

}
