#pragma once

#include "game/progress.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// Every item the player can hold, by the kind the Items page browses it as. Guns go to and from the camp gun locker.
// Everything else goes to and from the inventory, the way a pickup or a sale does.
namespace tdgm::game::items_browse {

enum class Kind : std::uint8_t { Weapons, Ammo, Throwables, Supplies, Materials, Utility, Story };
// The Show filter. Owned is held now, or in the locker for a gun.
enum class Show : std::uint8_t { All, Owned, Missing };

// Null when the kind can be browsed in this game build. Otherwise the reason, for the menu.
const char* Missing(Kind kind);

struct Row {
    std::string key;
    std::string label;
    // What you hold, such as "3" or "12 / 30", or where a gun is.
    std::string value;
    std::string section;
    // The game's icon, from item_icons. Null until it is ready. aspect is its width over its height.
    void* icon = nullptr;
    float iconAspect = 1.0f;
    // A gun's condition, 1 for Junk to 5 for Special Forces, which the icon shows in the game's colour. 0 for none.
    int condition = 0;
};

// Game thread. The kind's items, grouped and sorted by name. Items with no name in the game are left out. Empty
// before the save is loaded.
std::vector<Row> Rows(Kind kind, Show show);

// Game thread. amount 0 means as many as fit, or all you hold. Null when it did, else why not.
const char* Give(Kind kind, std::string_view key, std::int32_t amount);
const char* Remove(Kind kind, std::string_view key, std::int32_t amount);

// Game thread. Give or Remove for every item the filter shows. Logs each item it changed.
progress::Change GiveShown(Kind kind, Show show, std::int32_t amount);
progress::Change RemoveShown(Kind kind, Show show, std::int32_t amount);

}
