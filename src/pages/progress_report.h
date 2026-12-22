#pragma once

#include "game/bike_parts.h"
#include "game/camps.h"
#include "game/progress.h"
#include "game/progress_clear.h"
#include "game/progress_level.h"
#include "pages/rows.h"

#include <format>
#include <string_view>

// What the Progress rows say after a change to the save, in Ironhorse's words.
namespace tdgm::pages::progress_report
{
    // A change that worked says how many, like "Learned 30 skills.". With no noun it's just "Collected 12.".
    inline Result Explain(game::progress::Change change, std::string_view verb, std::string_view noun, const char* nothing)
    {
        using game::progress::Outcome;
        switch (change.outcome)
        {
        case Outcome::Done:
            if (change.count <= 0)
                return Done();
            if (noun.empty())
                return Done(std::format("{} {}.", verb, change.count));
            return Done(std::format("{} {} {}{}.", verb, change.count, noun, change.count == 1 ? "" : "s"));
        case Outcome::NotLoaded:
            return Failed("Not loaded yet.");
        case Outcome::Nothing:
            return Failed(nothing);
        case Outcome::Locked:
            return Failed("Every skill you can reach is learned. The rest unlock as you play.");
        case Outcome::Failed:
            break;
        }
        return Failed("The game refused it.");
    }

    inline Result Explain(game::progress_level::Outcome outcome)
    {
        using game::progress_level::Outcome;
        switch (outcome)
        {
        case Outcome::Done:
            return Done();
        case Outcome::NotLoaded:
            return Failed("Not loaded yet.");
        case Outcome::AtMax:
            return Failed("Already at the max.");
        case Outcome::NotHigher:
            return Failed("Pick a level above yours.");
        case Outcome::NotSafe:
            return Failed("Not safe to save here.");
        case Outcome::Failed:
            break;
        }
        return Failed("The game refused it.");
    }

    inline Result Explain(game::progress_clear::Outcome outcome)
    {
        using game::progress_clear::Outcome;
        switch (outcome)
        {
        case Outcome::Done:
            return Done();
        case Outcome::NotLoaded:
            return Failed("Not loaded yet.");
        case Outcome::InHordeAssault:
            return Failed("Not during Horde Assault.");
        case Outcome::Nothing:
            return Failed("Already done.");
        case Outcome::Failed:
            break;
        }
        return Failed("The game refused it.");
    }

    inline Result Explain(game::camps::Outcome outcome)
    {
        using game::camps::Outcome;
        switch (outcome)
        {
        case Outcome::Done:
            return Done();
        case Outcome::NotLoaded:
            return Failed("Not loaded yet.");
        case Outcome::NoCamp:
            return Failed("Camp not found.");
        case Outcome::AtMax:
            return Failed("Already at max trust.");
        case Outcome::Failed:
            break;
        }
        return Failed("The game refused it.");
    }

    inline Result Unlocked(game::bike_parts::Unlock unlock)
    {
        if (unlock.failure)
            return Failed(unlock.failure);
        return unlock.added > 0 ? Done(std::format("Unlocked {}.", unlock.added)) : Done("Already all unlocked.");
    }
}
