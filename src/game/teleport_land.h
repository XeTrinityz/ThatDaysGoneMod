#pragma once

#include "sdk/ue.h"

#include <optional>

namespace tdgm::game::teleport_land {

// The pawn's origin is the middle of its capsule, so it stands this far above the ground.
inline constexpr float kGroundLift = 100.0f;
// A trace down from this height finds the highest ground anywhere on the map.
inline constexpr float kTraceTop = 500000.0f;
// How far to the right of the player the bike lands when it is brought along.
inline constexpr float kBikeSide = 250.0f;

struct Spot {
    sdk::ue::FVector at;
    float yaw;
};

// How far around the target height a jump looks for ground before it falls back to the trace from top.
struct Band {
    // Extra height over the target the ground may have, for uphill.
    float climb;
    // How far under the target the ground may be, for downhill.
    float drop;
};

struct Trip {
    // What the trip is for, in the log.
    const char* what;
    // The bike while riding, the pawn on foot.
    sdk::ue::UObject* mover;
    bool riding;
    bool bringBike;
    sdk::ue::FVector target;
    float yaw;
    // The ground is the highest blocking point under the target below this height.
    float top;
    // Where the mover goes back to when no ground turns up.
    Spot from;
    // When set, the ground is first looked for close to the target height. A trace from high up finds rock tops, roofs
    // and tree tops first.
    std::optional<Band> band;
};

// Game thread. The first blocking point from start to end, ignoring the player and the bike. Empty when nothing is hit.
std::optional<sdk::ue::FVector> Trace(const sdk::ue::FVector& start, const sdk::ue::FVector& end);

// Game thread. The height of the ground under a mover whose origin is at. Riding, at is the bike's.
float FloorUnder(const sdk::ue::FVector& at, bool riding);

// Game thread. The closest ground at x, y from 2 m up to reach above floor, or below it when up is false, with 2 m of
// room over it. Never the floor itself. Empty when there is none.
std::optional<sdk::ue::FVector> NextGround(float x, float y, float floor, float reach, bool up);

// Game thread. False when the actor was not moved, for example when it does not fit there.
bool TeleportActor(sdk::ue::UObject* actor, const sdk::ue::FVector& location, float yaw);

// Game thread. Puts the bike on the ground to the right of pawnAt, facing yaw, and stops it. It only lands within a few
// metres of the height of the ground under pawnAt. False when it was not moved, or the bike is the player.
bool PlaceBike(sdk::ue::UObject* bike, const sdk::ue::FVector& pawnAt, float yaw);

// Game thread. Lands the mover on the ground under the target. Until that ground has collision, the mover waits at the
// target for up to 10 seconds and is then sent back. A new trip replaces one still in the air. False, with nothing
// moved, when the target is close by and has no ground under it.
bool Start(const Trip& trip);

// Game thread. Where the trip still in the air started. Empty when none is.
std::optional<Spot> InAirFrom();

// Game thread. Drops the trip still in the air and leaves the mover where it is.
void Cancel();

}
