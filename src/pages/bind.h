#pragma once

#include "xt/features/feature.h"

// Ties a row to a game setter that holds a change while it's called and puts the game back when it's called with the
// default.
namespace tdgm::pages
{
    inline void Bind(xt::Toggle* row, bool (*apply)(bool))
    {
        row->tick = [apply] { apply(true); };
        row->restore = [apply] { apply(false); };
    }

    inline void Bind(xt::Slider* row, bool (*apply)(float))
    {
        row->tick = [row, apply] { apply(row->Value()); };
        row->restore = [row, apply] { apply(row->Default()); };
    }
}
