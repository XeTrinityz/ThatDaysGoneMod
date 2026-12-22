#include "game/storylines.h"

#include "xt/core/log.h"
#include "game/completion.h"
#include "game/text.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <span>

namespace tdgm::game::storylines {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// Caps on counts read from game memory, well above what the game holds. A larger count means a bad read.
constexpr std::int32_t kMaxLines = 64;
constexpr std::int32_t kMaxAssets = 512;

// EMissionStates. The journal counts a job or mission as done when it is completed or failed.
constexpr std::uint8_t kCompleted = 4;
constexpr std::uint8_t kFailed = 5;

// BendStoryLineData keeps its storylines in a C array, one per EStoryLines entry. Offsets are from the object.
struct Layout {
    std::size_t linesAt = 0;
    std::int32_t lineCount = 0;
    std::int32_t lineSize = 0;
    sdk::ue::UStruct* lineType = nullptr;
    std::size_t titleAt = 0;
    std::size_t jobStateAt = 0;
    std::size_t missionStateAt = 0;
    std::size_t jobPrimaryAt = 0;
    std::size_t missionPrimaryAt = 0;
    // The name and the description. The journal lists a job by its description, the map by its name.
    std::array<std::size_t, 2> jobTextAt{};
    std::array<std::size_t, 2> missionTextAt{};
};

// Where the mission and the job sit in a BendStoryLineAssets entry.
struct AssetLayout {
    const sdk::ue::UStruct* type = nullptr;
    std::size_t missionAt = 0;
    std::size_t jobAt = 0;
};

// Game thread only. The caches are cleared when the storyline data changes, which is once per world.
const UObject* data = nullptr;
// From the last Read that found everything.
std::optional<Layout> resolved;
std::optional<AssetLayout> assetLayout;
std::vector<std::optional<std::string>> titles;
std::unordered_map<const UObject*, std::vector<std::string>> namesOf;
bool loggedMiss = false;
bool loggedBook = false;

bool IsOfClass(const UObject* field, std::string_view className)
{
    return sdk::engine::NameEquals(sdk::ue::NameOf(sdk::ue::ClassOf(field)), className);
}

std::optional<std::size_t> At(std::string_view className, std::span<const std::string_view> path,
                              std::string_view propertyClass)
{
    return sdk::reflect::PathOffset(sdk::reflect::FindClass(className), path, propertyClass);
}

// The reason when something is missing, else null.
const char* Resolve(Layout& layout)
{
    if (const char* miss = text::Missing()) {
        return miss;
    }
    const sdk::ue::UProperty* lines =
        sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendStoryLineData), names::kStoryLines);
    layout.lineType = lines && IsOfClass(lines, names::kStructProperty) ? sdk::ue::StructOf(lines) : nullptr;
    if (!layout.lineType) {
        return "Needs BendStoryLineData.StoryLines. Not found in this game build.";
    }
    layout.linesAt = static_cast<std::size_t>(sdk::ue::OffsetOf(lines));
    layout.lineCount = sdk::ue::ArrayDimOf(lines);
    layout.lineSize = sdk::ue::ElementSizeOf(lines);
    const auto title = sdk::reflect::PathOffset(layout.lineType, std::array{names::kStoryLineTitle},
                                                names::kTextProperty);
    const auto end = static_cast<std::int64_t>(layout.linesAt) +
                     static_cast<std::int64_t>(layout.lineCount) * layout.lineSize;
    if (!title || layout.lineCount <= 0 || layout.lineCount > kMaxLines || layout.lineSize <= 0 ||
        end > sdk::ue::PropertiesSizeOf(sdk::reflect::FindClass(names::kBendStoryLineData)) ||
        !sdk::reflect::FindProperty(layout.lineType, names::kStoryLineAssets)) {
        return "Needs BendStoryLinesData.StoryLineTitle. Not found in this game build.";
    }
    layout.titleAt = *title;
    const auto jobState = At(names::kJobClassInfo, std::array{names::kJobCurrentState}, names::kByteProperty);
    const auto jobName =
        At(names::kJobClassInfo, std::array{names::kStoredJobData, names::kJobNameText}, names::kTextProperty);
    const auto jobDescription =
        At(names::kJobClassInfo, std::array{names::kStoredJobData, names::kJobDescriptionText}, names::kTextProperty);
    const auto jobPrimary =
        At(names::kJobClassInfo, std::array{names::kStoredJobData, names::kPrimaryStoryLine}, names::kByteProperty);
    if (!jobState || !jobName || !jobDescription || !jobPrimary) {
        return "Needs JobClassInfo.StoredJobData.JobNameText. Not found in this game build.";
    }
    layout.jobStateAt = *jobState;
    layout.jobPrimaryAt = *jobPrimary;
    layout.jobTextAt = {*jobName, *jobDescription};
    const auto missionState =
        At(names::kBendMissionData, std::array{names::kCurrentMissionState}, names::kByteProperty);
    const auto missionName =
        At(names::kBendMissionData, std::array{names::kMissionNameText}, names::kTextProperty);
    const auto missionDescription =
        At(names::kBendMissionData, std::array{names::kMissionDescriptionText}, names::kTextProperty);
    const auto missionPrimary =
        At(names::kBendMissionData, std::array{names::kPrimaryStoryLine}, names::kByteProperty);
    if (!missionState || !missionName || !missionDescription || !missionPrimary) {
        return "Needs BendMissionData.MissionNameText. Not found in this game build.";
    }
    layout.missionStateAt = *missionState;
    layout.missionPrimaryAt = *missionPrimary;
    layout.missionTextAt = {*missionName, *missionDescription};
    if (!sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMode), names::kMissionManager) ||
        !sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendGameMission), names::kStoryLineData)) {
        return "Needs BendGameMission.StoryLineData. Not found in this game build.";
    }
    return nullptr;
}

// The game mode's mission manager keeps the storylines.
const UObject* Data()
{
    if (sdk::engine::IsLive(data)) {
        return data;
    }
    UObject* manager = sdk::reflect::ReadObject(completion::GameMode(), names::kMissionManager);
    const UObject* found =
        sdk::engine::IsLive(manager) ? sdk::reflect::ReadObject(manager, names::kStoryLineData) : nullptr;
    if (!sdk::engine::IsLive(found) || !sdk::reflect::IsA(found, sdk::reflect::FindClass(names::kBendStoryLineData))) {
        found = nullptr;
    }
    if (found != data) {
        data = found;
        titles.clear();
        namesOf.clear();
        loggedBook = false;
    }
    return data;
}

// Every BendStoryLineAssets array has the same element type, so this is worked out once.
const AssetLayout* Assets(const sdk::reflect::ArrayView& assets)
{
    if (assetLayout && assetLayout->type == assets.elementType) {
        return &*assetLayout;
    }
    const auto mission =
        sdk::reflect::PathOffset(assets.elementType, std::array{names::kMissionData}, names::kObjectProperty);
    const auto job = sdk::reflect::PathOffset(assets.elementType, std::array{names::kJobData}, names::kObjectProperty);
    if (!mission || !job) {
        if (!loggedMiss) {
            loggedMiss = true;
            xt::log::Warn("storylines: BendStoryLineAssets has no MissionData or JobData");
        }
        return nullptr;
    }
    assetLayout = AssetLayout{assets.elementType, *mission, *job};
    return &*assetLayout;
}

const std::vector<std::string>& NamesOf(const UObject* item, std::span<const std::size_t> textAt)
{
    const auto [it, added] = namesOf.try_emplace(item);
    if (added) {
        for (const std::size_t at : textAt) {
            std::string name = Key(text::Read(reinterpret_cast<const std::byte*>(item) + at));
            if (!name.empty() && std::ranges::find(it->second, name) == it->second.end()) {
                it->second.push_back(std::move(name));
            }
        }
    }
    return it->second;
}

const std::string& Title(std::size_t index, const std::byte* text)
{
    if (!titles[index]) {
        titles[index] = text::Read(text);
    }
    return *titles[index];
}

}

std::string Key(std::string_view text)
{
    while (!text.empty() && (text.back() == ' ' || text.back() == '.' || text.back() == ':')) {
        text.remove_suffix(1);
    }
    while (!text.empty() && text.front() == ' ') {
        text.remove_prefix(1);
    }
    std::string key(text);
    std::ranges::transform(key, key.begin(), [](char c) {
        return static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    });
    return key;
}

const UObject* Book::ItemNamed(std::string_view placeName) const
{
    const std::string name = Key(placeName);
    if (const auto it = byName.find(name); it != byName.end()) {
        return it->second;
    }
    // The longest start that ends a word, for a job name with its objective after it.
    for (std::size_t at = name.size(); at-- > 0;) {
        if (name[at] != ' ' && name[at] != ':') {
            continue;
        }
        if (const auto it = byName.find(Key(std::string_view(name).substr(0, at))); it != byName.end()) {
            return it->second;
        }
    }
    return nullptr;
}

std::optional<std::size_t> Book::LineOf(std::uint8_t storyline) const
{
    return storyline >= 1 && storyline <= lines.size() ? std::optional<std::size_t>(storyline - 1u) : std::nullopt;
}

Book Read()
{
    Book book;
    Layout layout;
    if (const char* miss = Resolve(layout)) {
        if (!loggedMiss) {
            loggedMiss = true;
            xt::log::Warn("storylines: {}", miss);
        }
        return book;
    }
    const UObject* current = Data();
    if (!current) {
        return book;
    }
    resolved = layout;
    titles.resize(static_cast<std::size_t>(layout.lineCount));
    const bool log = !loggedBook;
    loggedBook = true;
    const auto* base = reinterpret_cast<const std::byte*>(current) + layout.linesAt;
    // The game skips the first entry, Uncategorized, as here.
    for (std::int32_t i = 1; i < layout.lineCount; ++i) {
        const std::byte* line = base + static_cast<std::size_t>(i) * static_cast<std::size_t>(layout.lineSize);
        Storyline story{Title(static_cast<std::size_t>(i), line + layout.titleAt)};
        std::string logged;
        const auto assets = sdk::reflect::ReadArray(line, layout.lineType, names::kStoryLineAssets);
        const AssetLayout* asset = assets && assets->count <= kMaxAssets ? Assets(*assets) : nullptr;
        for (std::int32_t j = 0; asset && j < assets->count; ++j) {
            ++story.total;
            const std::byte* entry = assets->At(j);
            const auto* mission = sdk::ue::Read<const UObject*>(entry, asset->missionAt);
            const auto* job = sdk::ue::Read<const UObject*>(entry, asset->jobAt);
            // As the journal does, an entry with a mission is counted by the mission alone.
            const UObject* item = sdk::engine::IsLive(mission) ? mission : sdk::engine::IsLive(job) ? job : nullptr;
            if (!item) {
                continue;
            }
            const bool isMission = item == mission;
            const auto state =
                sdk::ue::Read<std::uint8_t>(item, isMission ? layout.missionStateAt : layout.jobStateAt);
            if (state == kCompleted || state == kFailed) {
                ++story.done;
            }
            for (const std::string& name : NamesOf(item, isMission ? layout.missionTextAt : layout.jobTextAt)) {
                book.byName.try_emplace(name, item);
                if (log) {
                    logged += std::format(" | {}", name);
                }
            }
        }
        if (log) {
            xt::log::Info("storylines: {} {} {}/{}{}", i, story.title.empty() ? "untitled" : story.title,
                            story.done, story.total, logged);
        }
        book.lines.push_back(std::move(story));
    }
    return book;
}

std::optional<Filing> FilingOf(const UObject* object)
{
    if (!resolved || !sdk::engine::IsLive(object)) {
        return std::nullopt;
    }
    if (sdk::reflect::IsA(object, sdk::reflect::FindClass(names::kJobClassInfo))) {
        return Filing{sdk::ue::Read<std::uint8_t>(object, resolved->jobPrimaryAt),
                      sdk::ue::Read<std::uint8_t>(object, resolved->jobStateAt)};
    }
    if (sdk::reflect::IsA(object, sdk::reflect::FindClass(names::kBendMissionData))) {
        return Filing{sdk::ue::Read<std::uint8_t>(object, resolved->missionPrimaryAt),
                      sdk::ue::Read<std::uint8_t>(object, resolved->missionStateAt)};
    }
    return std::nullopt;
}

std::string NameOf(const UObject* object)
{
    if (!resolved || !sdk::engine::IsLive(object)) {
        return {};
    }
    const bool job = sdk::reflect::IsA(object, sdk::reflect::FindClass(names::kJobClassInfo));
    const std::size_t at = job ? resolved->jobTextAt[0] : resolved->missionTextAt[0];
    return text::Read(reinterpret_cast<const std::byte*>(object) + at);
}

}
