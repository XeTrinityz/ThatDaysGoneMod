#include "game/world_horde.h"

#include "xt/core/log.h"
#include "sdk/call.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/offsets.h"
#include "sdk/reflect.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

namespace tdgm::game::world_horde {
namespace {

namespace names = sdk::names;
namespace offsets = sdk::offsets;
using sdk::ue::UObject;

// Game thread only. The game's own cap, read before our first change and again whenever the game sets its own.
std::int32_t gameCap = 0;
// The cap we last wrote, or empty while the game's own is in place.
std::optional<std::int32_t> written;

sdk::ue::UClass* CrowdClass()
{
    return sdk::reflect::FindClass(names::kCrowdManagerActor);
}

sdk::ue::UFunction* Function(std::string_view function)
{
    return sdk::reflect::FindFunction(CrowdClass(), function);
}

// Get and Set go straight to the crowd sim through its global and never check it, so it must exist first.
bool CrowdReady()
{
    const auto* global =
        reinterpret_cast<const std::byte* const*>(sdk::engine::Resolve(offsets::kCrowdManager).address);
    const std::byte* manager = global ? *global : nullptr;
    return manager && sdk::ue::Read<const std::byte*>(manager, offsets::kCrowdPoses);
}

// Neither function reads the actor it is called on, so the class default object serves and no search is needed.
UObject* Target()
{
    return CrowdReady() ? sdk::reflect::DefaultObject(CrowdClass()) : nullptr;
}

std::optional<std::int32_t> ReadCap(UObject* crowd)
{
    sdk::call::Params params(Function(names::kGetMaxCrowdMembersActive));
    if (!sdk::call::Invoke(crowd, params)) {
        return std::nullopt;
    }
    return params.GetInt(names::kReturnValue);
}

bool WriteCap(UObject* crowd, std::int32_t cap)
{
    sdk::call::Params params(Function(names::kSetMaxCrowdMembersActive));
    return params.SetInt(names::kMaxActive, cap) && sdk::call::Invoke(crowd, params);
}

}

const char* MissingHordeSize()
{
    return Function(names::kGetMaxCrowdMembersActive) && Function(names::kSetMaxCrowdMembersActive) &&
                   sdk::engine::Resolve(offsets::kCrowdManager).address
               ? nullptr
               : "Needs CrowdManagerActor.SetMaxCrowdMembersActive. Not found in this game build.";
}

bool SetHordeSize(float scale)
{
    const bool restoring = std::fabs(scale - 1.0f) < 0.001f;
    if (restoring && !written) {
        return true;
    }
    UObject* crowd = Target();
    const auto cap = crowd ? ReadCap(crowd) : std::nullopt;
    if (!cap) {
        return false;
    }
    if (*cap != written) {
        gameCap = *cap;
    }
    const std::int32_t target =
        restoring ? gameCap : std::max<std::int32_t>(1, static_cast<std::int32_t>(std::lround(gameCap * scale)));
    if (target != *cap) {
        if (!WriteCap(crowd, target)) {
            return false;
        }
        xt::log::Info("crowd cap {} to {}, the game's own is {}", *cap, target, gameCap);
    }
    written = restoring ? std::nullopt : std::optional<std::int32_t>(target);
    return true;
}

}
