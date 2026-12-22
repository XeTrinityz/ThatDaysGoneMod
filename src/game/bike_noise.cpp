#include "game/bike_noise.h"

#include "xt/core/log.h"
#include "game/session.h"
#include "sdk/engine.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

#include <limits>

namespace tdgm::game::bike_noise {
namespace {

namespace names = sdk::names;
using sdk::ue::UObject;

// No speed reaches it, so the bike's tick never reports a noise.
constexpr float kNever = std::numeric_limits<float>::max();

// Game thread only.
UObject* silentBike = nullptr;
float savedThreshold = 0.0f;

void PutBack()
{
    if (sdk::engine::IsLive(silentBike) &&
        sdk::reflect::WriteFloat(silentBike, names::kMakeNoiseThreshold, savedThreshold)) {
        xt::log::Info("silent bike off, noise threshold put back to {}", savedThreshold);
    }
    silentBike = nullptr;
}

}

const char* MissingSilent()
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kVehiclePawn), names::kMakeNoiseThreshold)
               ? nullptr
               : "Needs VehiclePawn.MakeNoiseThreshold. Not found in this game build.";
}

bool SetSilent(bool on)
{
    UObject* bike = session::Bike();
    if (!on || bike != silentBike) {
        PutBack();
    }
    if (!on || !bike) {
        return true;
    }
    const auto threshold = sdk::reflect::ReadFloat(bike, names::kMakeNoiseThreshold);
    if (!threshold) {
        return false;
    }
    // Checked every frame, so a value the game sets again is caught and saved.
    if (*threshold != kNever) {
        savedThreshold = *threshold;
        if (!sdk::reflect::WriteFloat(bike, names::kMakeNoiseThreshold, kNever)) {
            return false;
        }
    }
    if (silentBike != bike) {
        xt::log::Info("silent bike on for {}, noise threshold was {}", sdk::engine::ObjectName(bike),
                        savedThreshold);
    }
    silentBike = bike;
    return true;
}

}
