#include "pages/locks.h"

#include "game/session.h"
#include "xt/core/guard.h"
#include "xt/core/log.h"
#include "xt/features/feature.h"

#include <atomic>
#include <deque>
#include <string>

namespace tdgm::pages::locks
{
    namespace
    {
        struct Check
        {
            const xt::Feature* row = nullptr;
            Missing missing = nullptr;
            bool cosmetic = false;
            // Set once on the game thread, read by the menu.
            std::atomic<bool> absent = false;
        };

        // A deque, so the blocks can keep pointers into it. Filled before the first frame.
        std::deque<Check> checks;
        std::atomic<bool> checked = false;
        std::atomic<bool> loaded = false;
        std::atomic<bool> horde = false;

        std::string Reason(const Check& check)
        {
            if (check.absent.load(std::memory_order_relaxed))
                return "Not in this game version. Check for an update.";
            if (check.cosmetic)
                return {};
            if (game::session::EngineFailed())
                return "Engine check failed. Check the log.";
            if (!loaded.load(std::memory_order_relaxed))
                return "Load a save first.";
            if (horde.load(std::memory_order_relaxed))
                return "Locked in Horde Assault.";
            return {};
        }

        void Add(xt::Feature* row, Missing missing, bool cosmetic)
        {
            Check& check = checks.emplace_back();
            check.row = row;
            check.missing = missing;
            check.cosmetic = cosmetic;
            row->block = [&check] { return Reason(check); };
        }

        void RunChecks()
        {
            for (Check& check : checks)
            {
                if (!check.missing)
                    continue;
                const char* reason = nullptr;
                if (!xt::guard::Run(check.row->Id(), [&] { reason = check.missing(); }))
                    reason = "its check faulted";
                if (reason)
                {
                    // The log keeps the symbol for bug reports. The menu says what a player can act on.
                    check.absent = true;
                    xt::log::Warn("feature {} locked: {}", check.row->Id(), reason);
                }
            }
        }
    }

    void Gameplay(xt::Feature* row, Missing missing)
    {
        Add(row, missing, false);
    }

    void Cosmetic(xt::Feature* row, Missing missing)
    {
        Add(row, missing, true);
    }

    void Refresh()
    {
        if (!checked && game::session::Ready())
        {
            RunChecks();
            checked = true;
        }
        // The title screen has a player controller but no Deacon, so the pawn says a save is loaded.
        const bool nowLoaded = game::session::Pawn() != nullptr;
        if (nowLoaded != loaded.exchange(nowLoaded))
            xt::log::Info("save {}", nowLoaded ? "loaded" : "gone");
        const bool nowHorde = game::session::InHordeAssault();
        if (nowHorde != horde.exchange(nowHorde))
            xt::log::Info("gameplay features {} for Horde Assault", nowHorde ? "locked" : "unlocked");
    }
}
