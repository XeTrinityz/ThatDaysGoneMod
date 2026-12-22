#include "game/objective.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tdgm::game::objective {
namespace {

namespace names = sdk::names;
using sdk::ue::FVector;
using sdk::ue::UObject;

// An actor class that carries a HUD marker, and the bools that must all be set for its marker to count.
struct Source {
    std::string_view className;
    std::array<std::string_view, 2> flags;
    bool mission;
};

// In the order they win a tie. A mission in progress shows its current step. Otherwise the HUD shows the tracked job's
// marker or the start of the tracked mission. The game turns a step's icon on only while the step is active.
constexpr std::array kSources{
    Source{names::kBendObjective, {names::kIsObjectiveActive, names::kIsIconActive}, true},
    Source{names::kBendJobMiniMapMarker, {names::kIsCurrentlyActive, names::kJobHasFocus}, false},
    Source{names::kBendGameMissionTrigger, {names::kCurrentlyTracked, {}}, false},
};

bool FlagsSet(const UObject* actor, const Source& source)
{
    for (std::string_view flag : source.flags) {
        if (!flag.empty() && !sdk::reflect::ReadBool(actor, flag).value_or(false)) {
            return false;
        }
    }
    return true;
}

// The HUD marker is a widget component the game shows and hides as the objective changes.
bool IconShown(const UObject* actor)
{
    UObject* icon = sdk::reflect::ReadObject(actor, names::kInWorldIconComponent);
    if (!sdk::engine::IsLive(icon)) {
        return false;
    }
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(icon), names::kIsVisible));
    return sdk::call::Invoke(icon, params) && params.GetBool(names::kReturnValue).value_or(false);
}

std::optional<FVector> Location(UObject* actor)
{
    sdk::call::Params params(sdk::reflect::FindFunction(sdk::ue::ClassOf(actor), names::kGetActorLocation));
    return sdk::call::Invoke(actor, params) ? params.GetVector(names::kReturnValue) : std::nullopt;
}

struct Found {
    Target target;
    std::size_t source;
    bool shown;
    float distance;
};

// A shown icon beats a hidden one, then the source order decides, then the distance.
bool Beats(const Found& a, const Found& b)
{
    if (a.shown != b.shown) {
        return a.shown;
    }
    if (a.source != b.source) {
        return a.source < b.source;
    }
    return a.distance < b.distance;
}

}

const char* Missing()
{
    sdk::ue::UClass* type = sdk::reflect::FindClass(names::kBendObjective);
    const bool found = sdk::reflect::FindProperty(type, names::kIsObjectiveActive) &&
                       sdk::reflect::FindProperty(type, names::kIsIconActive) &&
                       sdk::reflect::FindProperty(type, names::kInWorldIconComponent) &&
                       sdk::reflect::FindFunction(sdk::reflect::FindClass(names::kActor), names::kGetActorLocation);
    return found ? nullptr : "Needs BendObjective.IsObjectiveActive. Not found in this game build.";
}

std::optional<Target> Current(const FVector& near)
{
    std::array<sdk::ue::UClass*, kSources.size()> classes{};
    for (std::size_t s = 0; s < kSources.size(); ++s) {
        classes[s] = sdk::reflect::FindClass(kSources[s].className);
    }
    std::optional<Found> best;
    std::int32_t seen = 0;
    const std::int32_t count = sdk::engine::ObjectCount();
    for (std::int32_t i = 0; i < count; ++i) {
        UObject* object = sdk::engine::ObjectAt(i);
        if (!object) {
            continue;
        }
        std::size_t s = 0;
        while (s < kSources.size() && !(classes[s] && sdk::reflect::IsA(object, classes[s]))) {
            ++s;
        }
        if (s == kSources.size() || sdk::engine::NameStartsWith(sdk::ue::NameOf(object), names::kDefaultPrefix) ||
            !FlagsSet(object, kSources[s])) {
            continue;
        }
        ++seen;
        const auto at = Location(object);
        if (!at) {
            continue;
        }
        const float dx = at->x - near.x;
        const float dy = at->y - near.y;
        const Found found{{*at, object, kSources[s].mission}, s, IconShown(object), dx * dx + dy * dy};
        if (!best || Beats(found, *best)) {
            best = found;
        }
    }
    if (!best) {
        xt::log::Info("objective: none active");
        return std::nullopt;
    }
    xt::log::Info("objective: {} of {} active, icon {}, at {:.0f} {:.0f} {:.0f}",
                    sdk::engine::ObjectName(best->target.actor), seen, best->shown ? "shown" : "hidden",
                    best->target.at.x, best->target.at.y, best->target.at.z);
    return best->target;
}

bool OwnedByObjective(const UObject* component)
{
    const UObject* owner = sdk::engine::IsLive(component) ? sdk::ue::OuterOf(component) : nullptr;
    return sdk::engine::IsLive(owner) && sdk::reflect::IsA(owner, sdk::reflect::FindClass(names::kBendObjective));
}

}
