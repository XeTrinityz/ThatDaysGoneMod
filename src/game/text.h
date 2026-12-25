#pragma once

#include <string>

namespace tdgm::game::text {

// Null when FText can be read in this game build. Otherwise the reason, for the menu.
const char* Missing();

// Game thread. The string the game shows for an FText in game memory, such as a TextProperty of a live object. The
// engine's own Conv_TextToString does the work, so the text comes out in the game's language. Empty when it cannot.
std::string Read(const void* text);

}
