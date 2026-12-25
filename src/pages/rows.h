#pragma once

#include "game/readout.h"
#include "pages/bind.h"
#include "pages/locks.h"
#include "xt/features/catalog.h"
#include "xt/features/feature.h"

#include <functional>
#include <optional>
#include <string>

// How the pages make their rows. Every row that touches the game gets its lock from here.
namespace tdgm::pages
{
    // What a job on the game thread says once it ran. An empty text is a plain Done.
    struct Result
    {
        std::string text;
        bool failed = false;
    };

    inline Result Done(std::string text = {})
    {
        return {std::move(text), false};
    }

    inline Result Failed(std::string why)
    {
        return {std::move(why), true};
    }

    // Null is a plain Done. Anything else is why the job couldn't act, the way the game layer reports it.
    inline Result Reason(const char* why)
    {
        return why ? Failed(why) : Done();
    }

    // A live number as an action row shows it, like 41,073, 3 / 5 or 64%. Empty when there's nothing to read yet.
    std::string Shown(const std::optional<game::readout::Value>& value);

    // A multiplier where 1x is the game's own, as Game, 1.5x and so on.
    std::string GameAtOne(float value);

    xt::Toggle* Switch(const char* id, const char* label, const char* help, bool (*apply)(bool), locks::Missing missing,
        bool cosmetic = false);

    xt::Slider* Scale(const char* id, const char* label, const char* help, float min, float max, float step,
        float initial, const char* unit, bool (*apply)(float), locks::Missing missing, bool cosmetic = false);

    // A button whose job runs on the game thread. Its result flashes on the row.
    xt::Button* Act(std::string id, std::string label, std::string help, std::function<Result()> job,
        locks::Missing missing, bool cosmetic = false);

    // A live value from the game for a card's header, read while the menu is open. Show it with Section::Show.
    xt::Readout* Stat(std::string id, std::string label, std::function<std::optional<game::readout::Value>()> read,
        locks::Missing missing);

    // A tab whose rows aren't ported yet, so it says so.
    void Later(xt::catalog::Page& page, const char* name);

    // Shows a live value from the game beside the button.
    void Reads(xt::Button* row, std::function<std::optional<game::readout::Value>()> read);
}
