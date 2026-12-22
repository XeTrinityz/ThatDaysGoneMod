#pragma once

#include "game/objective.h"
#include "game/teleport_land.h"

#include <optional>

namespace tdgm::game::teleport {

// A spot in the world. Unreal units, which are centimetres, and the yaw in degrees.
struct Place {
    float x;
    float y;
    float z;
    float yaw;
};

// Markers float over the ground and some sit inside a hill, so the landing looks both ways around the marker height.
inline constexpr teleport_land::Band kMarkerBand{1500.0f, 1500.0f};

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* MissingWaypoint();
const char* MissingTeleport();
// The objective marker and the landing.
const char* MissingMission();
// Finding the ground under a spot and landing on it.
const char* MissingLanding();
// Reading where the camera looks.
const char* MissingAim();

// Game thread. Empty when there is no player.
std::optional<Place> Here();

// Every move below remembers where it started, so GoBack can return there. Riding, the bike moves with the rider.
// On foot, bringBike puts the bike beside you. Each returns false when nothing moved.

// Game thread. Goes straight to the place.
bool Go(const Place& place, bool bringBike);

// Game thread. Lands on the ground under the place, tracing down from just above it. For spots read off the map,
// which can sit on a roof or in the air.
bool GoLand(const Place& place, bool bringBike, std::optional<teleport_land::Band> band = std::nullopt);

// Game thread. Goes to the marker on the map and lands on the ground under it. When that ground has not loaded yet,
// the player waits in the air for up to 10 seconds, then is sent back. False when there is no marker or no player.
bool GoToWaypoint(bool bringBike);

// Game thread. Goes to the HUD marker of the objective you track and lands on the ground there. Falls back to the end
// of the map's route to it. False when no objective marker is shown or there is no player.
bool GoToMissionMarker(bool bringBike);

// Game thread. Lands at the objective. When it rides on your bike you land beside the bike.
bool GoToObjective(const objective::Target& target, bool bringBike);

// Game thread. Goes to where the last move started. Twice in a row swaps between two spots. Kept in memory only.
bool GoBack(bool bringBike);

// Game thread. Moves that many metres along the way you face and lands on the ground there.
bool JumpForward(float metres, bool bringBike);

// Game thread. Like JumpForward, but backward. You keep facing the same way.
bool JumpBackward(float metres, bool bringBike);

// Game thread. Lands on the closest roof, ledge or cliff top 2 m to that many metres over the floor you stand on, with
// room to stand there. Facing a wall, the spot just past it counts too. False, with nothing moved, when there is none.
bool JumpUp(float metres, bool bringBike);

// Game thread. Lands on the closest ground 2 m to that many metres under the floor you stand on, with room to stand
// there. Facing an edge, the spot just past it counts too. False, with nothing moved, when there is none.
bool JumpDown(float metres, bool bringBike);

// Game thread. Goes to the first thing the camera looks at within a kilometre and lands on the ground there.
bool GoToAimPoint(bool bringBike);

}
