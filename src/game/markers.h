#pragma once

#include <array>
#include <cstddef>

namespace xt {
class Choice;
class Slider;
class Toggle;
}

// Enemies, animals and things to pick up, drawn over the game by the kit.
namespace tdgm::game::markers {

enum class Kind { Freakers, Hordes, Nests, People, Animals, Supplies, Weapons, Traps, Plants, Collectibles, Count };
inline constexpr std::size_t kKinds = static_cast<std::size_t>(Kind::Count);

// The rows of one kind.
struct Rows {
    xt::Toggle* shown = nullptr;
    // In metres.
    xt::Slider* range = nullptr;
    xt::Choice* style = nullptr;
    // Only for kinds that can be hurt.
    xt::Toggle* health = nullptr;
};

// Null when everything the kinds need exists in this game build. Otherwise the reason, for the menu.
const char* MissingPawns();
const char* MissingHordes();
const char* MissingPickups();
const char* MissingNests();

// Before the first frame. In the order of Kind.
void Use(const std::array<Rows, kKinds>& rows);

// Game thread, once per frame. Does nothing while every row is off.
void Update();

}
