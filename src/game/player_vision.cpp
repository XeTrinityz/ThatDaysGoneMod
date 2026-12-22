#include "game/player_vision.h"

#include "game/player_scaled.h"
#include "game/session.h"
#include "sdk/names.h"
#include "sdk/reflect.h"

namespace tdgm::game::player_vision {
namespace {

namespace names = sdk::names;

// Game thread only. The two view distances are only copied into this one, so scaling them does nothing once the
// copy is made. The game starts it at 1500, the same as SurvivalVisionViewDistance.
player_scaled::ScaledFloat currentDistance{names::kCurrentFocusModeDistanceSetting};

}

const char* MissingRange()
{
    return sdk::reflect::FindProperty(sdk::reflect::FindClass(names::kBendPlayerController),
                                      names::kCurrentFocusModeDistanceSetting)
               ? nullptr
               : "Needs BendPlayerController.CurrentFocusModeDistanceSetting. Not found in this game build.";
}

bool SetRangeScale(float scale)
{
    return currentDistance.Apply(session::PlayerController(), scale);
}

}
