#pragma once

#include <cstdint>
#include <optional>

namespace tdgm::game::readout {

// A live number an action row shows next to its button, such as a camp's credits. max is set when the number has a
// cap worth showing, such as full trust. percent shows the value as 64%, the way the game shows bike fuel.
struct Value {
    std::int64_t value = 0;
    std::optional<std::int64_t> max;
    bool percent = false;
};

}
