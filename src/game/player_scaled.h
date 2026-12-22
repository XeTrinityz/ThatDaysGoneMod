#pragma once

#include "sdk/ue.h"

#include <string_view>

namespace tdgm::game::player_scaled {

// A float property the mod scales on top of the value the game gave it. When the game writes its own value while the
// scale is on, that value becomes the new base. Game thread only.
class ScaledFloat {
public:
    explicit ScaledFloat(std::string_view property) : property_(property) {}

    // Writes the base times scale on the object. A scale of 1 puts the base back. False when the object or its
    // property cannot be read yet.
    bool Apply(sdk::ue::UObject* object, float scale);
    // Puts the base back on the object it was last applied to, unless the game has changed the value since.
    void PutBack();

private:
    std::string_view property_;
    sdk::ue::UObject* object_ = nullptr;
    float base_ = 0.0f;
    float written_ = 0.0f;
    float scale_ = 1.0f;
};

}
