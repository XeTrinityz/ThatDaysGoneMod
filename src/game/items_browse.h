#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Every item the player can hold, by the kind the Items page browses it as. Guns go to and from the camp gun locker.
// Everything else goes to and from the inventory, the way a pickup or a sale does.
namespace tdgm::game::items_browse {

enum class Kind : std::uint8_t { Weapons, Ammo, Throwables, Supplies, Materials, Utility, Story };

// Null when the kind can be browsed in this game build. Otherwise the reason, for the menu.
const char* Missing(Kind kind);

struct Row {
    std::string key;
    std::string label;
    // What you hold, such as "3" or "12 / 30", or where a gun is.
    std::string value;
    std::string section;
    // The game's icon, from item_icons. Null until it is ready.
    void* icon = nullptr;
    // True while the game still loads the icon, so the list is worth reading again soon.
    bool iconWaiting = false;
    // A gun's condition, 1 for Junk to 5 for Special Forces, which the icon shows in the game's colour. 0 for none.
    int condition = 0;
    // Held now, or in the locker for a gun.
    bool owned = false;
};

// Game thread. The kind's items, grouped and sorted by name. Items with no name in the game are left out. Empty
// before the save is loaded.
std::vector<Row> Rows(Kind kind);

// Game thread. amount 0 means as many as fit, or all you hold. Null when it did, else why not.
const char* Give(Kind kind, std::string_view key, std::int32_t amount);
const char* Remove(Kind kind, std::string_view key, std::int32_t amount);

}
