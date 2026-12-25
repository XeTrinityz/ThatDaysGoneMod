#include "game/player_scaled.h"

#include "xt/core/log.h"
#include "sdk/engine.h"
#include "sdk/reflect.h"

#include <cmath>

namespace tdgm::game::player_scaled {
namespace {

// Speeds and distances are hundreds of units, so a gap this small is the same value read back.
constexpr float kSame = 0.01f;

}

bool ScaledFloat::Apply(sdk::ue::UObject* object, float scale)
{
    if (std::fabs(scale - 1.0f) < kSame) {
        PutBack();
        return true;
    }
    const auto current = object ? sdk::reflect::ReadFloat(object, property_) : std::nullopt;
    if (!current) {
        return false;
    }
    if (object != object_) {
        PutBack();
        object_ = object;
        base_ = *current;
    } else if (std::fabs(*current - written_) >= kSame) {
        base_ = *current;
    }
    if (std::fabs(base_ * scale - written_) >= kSame || scale != scale_) {
        xt::log::Info("{} {:.2f}x on {}, its own value {:.0f}", property_, scale, sdk::engine::ObjectName(object),
                        base_);
    }
    written_ = base_ * scale;
    scale_ = scale;
    if (*current != written_) {
        sdk::reflect::WriteFloat(object, property_, written_);
    }
    return true;
}

void ScaledFloat::PutBack()
{
    if (object_ && sdk::engine::IsLive(object_)) {
        const auto current = sdk::reflect::ReadFloat(object_, property_);
        if (current && std::fabs(*current - written_) < kSame) {
            sdk::reflect::WriteFloat(object_, property_, base_);
            xt::log::Info("{} put back to {:.0f} on {}", property_, base_, sdk::engine::ObjectName(object_));
        }
    }
    object_ = nullptr;
    scale_ = 1.0f;
}

}
