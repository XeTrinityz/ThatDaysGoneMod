#include "pages/pages.h"

#include "game/combat.h"
#include "game/threats.h"
#include "game/threats_kill.h"
#include "game/world.h"
#include "game/world_horde.h"
#include "game/world_rules.h"
#include "pages/rows.h"
#include "xt/features/catalog.h"

#include <chrono>
#include <cmath>
#include <ctime>
#include <format>
#include <optional>
#include <string>

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;

        // Far past any real save.
        constexpr float MaxDaysGone = 9999.0f;
        // Matches the confirm text below.
        constexpr float KillRadius = 50.0f;
        constexpr int HoursPerDay = 24;
        constexpr auto SyncEvery = std::chrono::seconds(1);
        constexpr float HalfDay = 12.0f;

        // Game thread only. Freeze Clock and Sync to PC Clock both stop the game's clock, so each knows if the other
        // holds it.
        bool freezeHeld = false;
        bool syncHeld = false;
        // The PC time last sent, in hours, or empty before the first.
        std::optional<float> syncedHours;
        std::chrono::steady_clock::time_point nextSync;

        float PcHours()
        {
            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_s(&local, &now);
            return static_cast<float>(local.tm_hour) + static_cast<float>(local.tm_min) / 60.0f +
                   static_cast<float>(local.tm_sec) / 3600.0f;
        }

        // The game's clock stands still while synced, so only these steps move it.
        void SyncClock(bool on)
        {
            if (!on)
            {
                syncHeld = false;
                syncedHours.reset();
                game::world::SetClockFrozen(freezeHeld);
                return;
            }
            if (!game::world::SetClockFrozen(true))
                return;
            syncHeld = true;
            const auto now = std::chrono::steady_clock::now();
            if (syncedHours && now < nextSync)
                return;
            const float hours = PcHours();
            // Only the PC passing midnight adds a day. Turning it on never does, and neither does a clock change of an
            // hour.
            const bool newDay = syncedHours && *syncedHours - hours > HalfDay;
            if (!game::world::SetTimeOfDay(hours, newDay))
                return;
            syncedHours = hours;
            nextSync = now + SyncEvery;
        }

        // Nothing on this page is saved apart from Freeze Enemies. Every other row starts at the game's own state.
        template <class Row>
        Row* Unsaved(Row* row)
        {
            row->saved = false;
            return row;
        }

        void AddTime(catalog::Tab& tab)
        {
            auto* timeOfDay = Make<Slider>("world.time_of_day", "Time of Day", "The clock keeps running after.", 0.0f,
                23.0f, 1.0f, 0.0f, "");
            timeOfDay->read = [] {
                const auto hour = game::world::Hour();
                return hour ? std::optional<float>(static_cast<float>(*hour)) : std::nullopt;
            };
            timeOfDay->write = [](float hour) {
                if (!syncHeld)
                    game::world::SetHour(static_cast<int>(std::lround(hour)));
            };
            timeOfDay->text = [](float hour) { return std::format("{:02}:00", static_cast<int>(std::lround(hour))); };
            locks::Gameplay(timeOfDay, game::world::MissingTime);

            auto* skip = Unsaved(Act("world.skip_hour", "Skip an Hour", "Moves to the start of the next hour.", [] {
                if (syncHeld)
                    return Failed("Sync to PC Clock is on.");
                const auto hour = game::world::Hour();
                if (!hour)
                    return Failed("No world yet.");
                const int next = (*hour + 1) % HoursPerDay;
                if (!game::world::SetHour(next))
                    return Failed("No world yet.");
                return Done(std::format("Now {:02}:00.", next));
            }, game::world::MissingTime));

            auto* timeSpeed = Unsaved(Scale("world.time_speed", "Time Speed", "How fast the clock runs.", 1.0f, 60.0f,
                1.0f, 1.0f, "x", game::world::SetTimeSpeed, game::world::MissingTimeSpeed));
            timeSpeed->text = GameAtOne;

            auto* freeze = Unsaved(Make<Toggle>("world.freeze_clock", "Freeze Clock", "Stops the clock where it is."));
            freeze->tick = [] {
                freezeHeld = true;
                game::world::SetClockFrozen(true);
            };
            freeze->restore = [] {
                freezeHeld = false;
                game::world::SetClockFrozen(syncHeld);
            };
            locks::Gameplay(freeze, game::world::MissingTimeSpeed);

            auto* sync = Unsaved(Make<Toggle>("world.sync_clock", "Sync to PC Clock", "Keeps the time on your PC's clock."));
            sync->tick = [] { SyncClock(true); };
            sync->restore = [] { SyncClock(false); };
            locks::Gameplay(sync, game::world::MissingSyncClock);

            auto* days = Make<Slider>("world.days_gone", "Days Gone", "The day count. This changes your save.", 1.0f,
                MaxDaysGone, 1.0f, 1.0f, "");
            days->read = [] {
                const auto count = game::world::DaysGone();
                return count ? std::optional<float>(static_cast<float>(*count)) : std::nullopt;
            };
            days->write = [](float count) { game::world::SetDaysGone(static_cast<int>(std::lround(count))); };
            days->text = [](float count) { return std::format("{}", static_cast<int>(std::lround(count))); };
            locks::Gameplay(days, game::world::MissingDaysGone);

            Add(tab, "Time", {timeOfDay, skip, timeSpeed, freeze, sync, days}).Look("clock", "amber");
        }

        void AddGame(catalog::Tab& tab)
        {
            auto* speed = Unsaved(Scale("world.game_speed", "Game Speed", "Slows down or speeds up the game.", 0.1f, 3.0f,
                0.1f, 1.0f, "x", game::world::SetGameSpeed, game::world::MissingGameSpeed));
            speed->text = GameAtOne;

            const auto labels = game::world_rules::DifficultyLabels();
            auto* difficulty = Make<Slider>("world.difficulty", "Difficulty", "This changes your save.", 0.0f,
                static_cast<float>(labels.size() - 1), 1.0f, 0.0f, "");
            difficulty->read = [] {
                const auto index = game::world_rules::Difficulty();
                return index ? std::optional<float>(static_cast<float>(*index)) : std::nullopt;
            };
            difficulty->write = [](float index) {
                game::world_rules::SetDifficulty(static_cast<std::size_t>(std::lround(index)));
            };
            difficulty->text = [](float index) {
                const auto names = game::world_rules::DifficultyLabels();
                const auto at = static_cast<std::size_t>(std::lround(index));
                return at < names.size() ? std::string(names[at]) : std::string("--");
            };
            locks::Gameplay(difficulty, game::world_rules::MissingDifficulty);

            Add(tab, "Game", {speed, difficulty}).Look("gamepad", "blue");
        }

        void AddRoads(catalog::Tab& tab)
        {
            Add(tab, "Roads",
                {
                    Unsaved(Switch("world.no_ambushes", "No Ambushes", "Ambushes and Marauder traps don't start.",
                        game::threats::SetNoAmbushes, game::threats::MissingNoAmbushes)),
                    Unsaved(Switch("world.quiet_roads", "Quiet Roads", "No roadside events at all.",
                        game::world_rules::SetQuietRoads, game::world_rules::MissingQuietRoads)),
                }).Look("road", "teal");
        }

        void AddEnemies(catalog::Tab& tab)
        {
            auto* horde = Unsaved(Scale("world.horde_size", "Horde Size", "How many freakers can be out.", 0.25f, 2.0f,
                0.25f, 1.0f, "x", game::world_horde::SetHordeSize, game::world_horde::MissingHordeSize));
            horde->text = GameAtOne;

            auto* kill = Unsaved(Act("world.kill_nearby", "Kill Nearby Enemies", "Everything within 50 m.", [] {
                const auto killed = game::threats_kill::KillNearby(KillRadius);
                if (!killed)
                    return Failed("No player yet.");
                return *killed > 0 ? Done(std::format("Killed {}.", *killed)) : Failed("No enemies nearby.");
            }, game::threats_kill::MissingKillNearby));
            kill->confirm = "Kills every enemy within 50 m of you, hordes too. It can break a mission.";

            Add(tab, "Enemies",
                {
                    horde,
                    Switch("world.freeze_enemies", "Freeze Enemies", "Enemies near you stop. Hordes don't.",
                        game::combat::SetFreezeEnemies, game::combat::MissingFreezeEnemies),
                    kill,
                }).Look("horde", "rose");
        }
    }

    void AddWorld()
    {
        auto& page = AddPage("World", "globe");
        auto& tab = AddTab(page, "World");
        AddTime(tab);
        AddGame(tab);
        AddRoads(tab);
        AddEnemies(tab);
    }
}
