#pragma once

#include "sdk/ue.h"

namespace tdgm::game::session {

// Game thread, once per frame, before the feature ticks. Finds and checks the shared objects.
void Tick();

// Game thread. Each is null until found, and again once the object dies.
sdk::ue::UObject* PlayerController();
sdk::ue::UObject* Pawn();
sdk::ue::UObject* Bike();

// Game thread. True while a Horde Assault run is active.
bool InHordeAssault();

// True once the player controller has been found, so every game class is loaded.
bool Ready();

// Any thread. Set once the selftest has run. Gameplay features lock while it is true.
void SetEngineFailed(bool failed);
bool EngineFailed();

}
