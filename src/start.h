#pragma once

// The mod's part of start and of each tick. The kit does the rest.
namespace tdgm::start
{
    // On the kit's start thread once the menu is up. Checks the game build, waits for the engine, runs the selftest
    // and puts in the game-thread hook.
    void Start();

    // Game thread, each tick before the features. Finds the session's objects and updates the locks.
    void Refresh(bool wanted);
}
