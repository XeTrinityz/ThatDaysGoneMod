#pragma once

namespace xt
{
    class Feature;
}

// Why a row can't be used right now. Ironhorse's rules: a row whose symbol is missing in this build locks for good,
// and gameplay rows also lock with no save loaded, while the engine check failed and during a Horde Assault run.
// Cosmetic rows, like Camera and HUD, only lock for a missing symbol.
namespace tdgm::pages::locks
{
    // A check that gives why the feature can't work in this game build, or null. It runs once on the game thread, as
    // soon as the session is ready.
    using Missing = const char* (*)();

    // Sets the row's block.
    void Gameplay(xt::Feature* row, Missing missing);
    void Cosmetic(xt::Feature* row, Missing missing);

    // Game thread, each tick after the session's. Runs the missing checks once and keeps the state the blocks read.
    void Refresh();
}
