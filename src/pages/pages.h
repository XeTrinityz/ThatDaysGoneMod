#pragma once

// Every page of the menu, in the order the rail shows them. The kit adds Settings after them.
namespace tdgm::pages
{
    void Add();

    // One per page file.
    void AddBike();
    void AddItems();
    void AddPlayer();
    void AddTeleport();
    void AddProgress();
    void AddWeapons();
    void AddWorld();

    // Game thread, once per frame, for rows that move with the frame.
    void Frame();
}
