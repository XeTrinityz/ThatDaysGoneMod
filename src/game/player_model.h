#pragma once

#include <string_view>

// Swaps Deacon's model for another character's look, the way the game dresses its Horde Assault characters.
namespace tdgm::game::player_model {

// Null when everything the feature needs exists in this game build. Otherwise the reason, for the menu.
const char* Missing();

// The path is one of sdk::looks::kLooks. All on the game thread.

// Puts the look on now. Null when it's on, otherwise why not. Deacon keeps what he has when it can't go on.
const char* Wear(std::string_view path);

// Puts the look back on when the game dressed Deacon again, like after a load or a change of outfit.
void Keep(std::string_view path);

// Puts back what the game last had on him.
void Restore();

}
