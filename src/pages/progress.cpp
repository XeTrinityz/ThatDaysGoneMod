#include "pages/pages.h"

#include "game/bike_parts.h"
#include "game/camps.h"
#include "game/collectibles.h"
#include "game/completion.h"
#include "game/discover.h"
#include "game/map_reveal.h"
#include "game/places_jobs.h"
#include "game/progress.h"
#include "game/progress_clear.h"
#include "game/progress_level.h"
#include "game/progress_xp.h"
#include "game/trophies.h"
#include "game/weapons_locker.h"
#include "pages/progress_report.h"
#include "pages/rows.h"
#include "xt/features/catalog.h"

#include <array>
#include <cctype>
#include <cmath>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;
        using progress_report::Explain;
        namespace level = game::progress_level;

        constexpr int CampAmount = 1000;
        constexpr std::array PointAmounts{1, 5, 10, 25};
        constexpr std::array XpAmounts{1000, 5000, 25000, 100000};

        // A kind's name as part of an id, like radio_broadcasts.
        std::string Slug(std::string_view name)
        {
            std::string slug;
            for (const char c : name)
                slug += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '_';
            return slug;
        }

        // Asks first with the whole story, since the change stays in the save. Red is kept for Steam, which can't be
        // undone by anything.
        Button* ForGood(Button* row, std::string question)
        {
            row->confirm = std::move(question);
            return row;
        }

        // A pick another row reads, like an amount. It's back to its default every start.
        template <class Row>
        Row* Pick(Row* row)
        {
            row->saved = false;
            return row;
        }

        Readout* Count(const char* id, const char* label, const char* help,
            std::optional<game::readout::Value> (*read)(), locks::Missing missing)
        {
            auto* row = Make<Readout>(id, label, help, [read] { return Shown(read()); });
            locks::Gameplay(row, missing);
            return row;
        }

        void AddDeacon(catalog::Page& page)
        {
            auto& tab = AddTab(page, "General");

            auto* save = Act("progress.deacon.save_now", "Save Now", "Saves the way a quick save does", [] {
                const level::Save save = level::SaveNow();
                if (save.outcome == level::Outcome::Done)
                    return Done("Saved.");
                if (save.outcome == level::Outcome::NotSafe && !save.reason.empty())
                    return Failed(std::format("Can't save: {}", save.reason));
                return Explain(save.outcome);
            }, level::MissingSave);
            Add(tab, "Save", {save}).Look("save", "blue");

            auto* points = Pick(Make<Choice>("progress.deacon.skill_point_amount", "Amount",
                "How many points each press adds", std::vector<std::string>{"1", "5", "10", "25"}));
            locks::Gameplay(points, game::progress::MissingSkillPoints);
            auto* addPoints = Act("progress.deacon.add_skill_points", "Add Skill Points", "Spend them in the skill menu",
                [points] {
                    return game::progress::AddSkillPoints(PointAmounts[static_cast<size_t>(points->Index())])
                               ? Done()
                               : Failed("Not loaded yet");
                },
                game::progress::MissingSkillPoints);
            addPoints->options = {points};
            auto* learn = ForGood(Act("progress.deacon.learn_all_skills", "Learn All Skills", "Every skill you can reach",
                                      [] {
                                          return Explain(game::progress::LearnAllSkills(), "Learned", "skill",
                                              "Already learned");
                                      },
                                      game::progress::MissingLearnSkills),
                "Buys every skill you can reach, free. Your skill points stay. This saves for good.");
            auto* pointsLeft = Stat("progress.deacon.skill_points", "Skill Points", game::progress::SkillPoints,
                game::progress::MissingSkillPoints);
            Add(tab, "Skills", {addPoints, learn}).Look("skill-tree", "amber").Show(pointsLeft, "star");

            auto* xpScale = Scale("progress.deacon.xp_multiplier", "XP Multiplier", "Scales the XP you earn", 1.0f, 10.0f,
                0.5f, 1.0f, "x", game::progress_xp::SetXpScale, game::progress_xp::MissingXpScale);
            xpScale->text = GameAtOne;
            auto* xpAmount = Pick(Make<Choice>("progress.deacon.xp_amount", "Amount", "How much XP each press adds",
                std::vector<std::string>{"1,000", "5,000", "25,000", "100,000"}));
            locks::Gameplay(xpAmount, level::MissingXp);
            auto* addXp = ForGood(Act("progress.deacon.add_xp", "Add XP", "Level ups bring their skill points",
                                      [xpAmount] {
                                          const level::Change change =
                                              level::AddXp(XpAmounts[static_cast<size_t>(xpAmount->Index())]);
                                          if (change.outcome != level::Outcome::Done)
                                              return Explain(change.outcome);
                                          return Done(std::format("Added {} XP. Level {}", change.gained, change.level));
                                      },
                                      level::MissingXp),
                "Adds the XP the way the game gives it, so level ups bring their skill points. Difficulty scales it like "
                "any XP. This saves for good.");
            Reads(addXp, game::completion::Xp);
            addXp->options = {xpAmount};
            auto* target = Pick(Scale("progress.deacon.level_target", "Target Level", "The level it raises you to", 1.0f,
                100.0f, 1.0f, 1.0f, "", nullptr, level::MissingSetLevel));
            auto* setLevel = ForGood(Act("progress.deacon.set_level", "Set Level", "Raises you to the target level",
                                         [target] {
                                             const level::Change change =
                                                 level::SetLevel(static_cast<int>(std::lround(target->Value())));
                                             if (change.outcome != level::Outcome::Done)
                                                 return Explain(change.outcome);
                                             return Done(std::format("Level {} now", change.level));
                                         },
                                         level::MissingSetLevel),
                "Raises your level to the target, with the skill points of every level on the way. It never lowers it. "
                "Past the max level it stops at the max. This saves for good.");
            Reads(setLevel, level::LevelAndMax);
            setLevel->options = {target};
            Add(tab, "Level", {xpScale, addXp, setLevel}).Look("rank", "purple");

            const auto injector = [](const char* id, const char* label, level::Stat stat, const char* name) {
                auto* row = ForGood(Act(id, label, "Uses every NERO injector on it",
                                        [stat] { return Explain(level::MaxInjector(stat).outcome); },
                                        level::MissingInjectors),
                    std::format("Same as using every NERO injector on {}. This saves for good.", name));
                Reads(row, [stat] { return level::Injectors(stat); });
                return row;
            };
            Add(tab, "NERO Injectors",
                {
                    injector("progress.deacon.injectors_health", "Max Health", level::Stat::Health, "health"),
                    injector("progress.deacon.injectors_stamina", "Max Stamina", level::Stat::Stamina, "stamina"),
                    injector("progress.deacon.injectors_focus", "Max Focus", level::Stat::Focus, "focus"),
                }).Look("syringe", "rose");
        }

        void AddUnlocks(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Unlocks");

            auto* recipes = ForGood(Act("progress.unlocks.recipes", "Unlock All Recipes", "Every crafting recipe",
                                        [] {
                                            return Explain(game::progress::UnlockAllRecipes(), "Unlocked", "recipe",
                                                "Already unlocked");
                                        },
                                        game::progress::MissingRecipes),
                "Unlocks every crafting recipe. This saves for good.");
            auto* parts = ForGood(Act("progress.unlocks.bike_parts", "Unlock All Bike Parts", "Owns every part, fits none",
                                      [] { return progress_report::Unlocked(game::bike_parts::UnlockAllParts()); },
                                      game::bike_parts::MissingParts),
                "Owns every part the mechanics sell, so you can fit any of them at a mechanic or on the Bike page. "
                "Nothing is fitted. This saves for good.");
            Reads(parts, game::bike_parts::OwnedParts);
            auto* paints = ForGood(Act("progress.unlocks.bike_paints", "Unlock All Paints", "Every paint, decal and accent",
                                       [] { return progress_report::Unlocked(game::bike_parts::UnlockAllPaints()); },
                                       game::bike_parts::MissingPaints),
                "Unlocks every paint and decal the mechanics sell, and every custom accent. Nothing is applied. This saves "
                "for good.");
            Reads(paints, game::bike_parts::UnlockedPaints);
            auto* weapons = ForGood(Act("progress.unlocks.weapons", "Unlock All Weapons", "Every gun into the camp locker",
                                        [] {
                                            return Explain(game::weapons_locker::UnlockAll(), "Unlocked", "weapon",
                                                "Already all unlocked");
                                        },
                                        game::weapons_locker::MissingUnlock),
                "Puts every gun and bow you can own in the camp gun locker, as if you bought it. No credits or trust "
                "needed. Test guns in the locker are taken out. This saves for good.");
            Reads(weapons, game::weapons_locker::Owned);
            auto* horde = ForGood(Act("progress.unlocks.horde_assault", "Unlock Horde Assault Items",
                                      "Every skin, ring and patch",
                                      [] { return Explain(game::progress_clear::GiveHordeAssaultItems().outcome); },
                                      game::progress_clear::MissingHordeAssaultItems),
                "Gives every Horde Assault skin, bike skin, ring and patch. Rings and patches come fully upgraded. It may "
                "unlock Horde Assault achievements on Steam. This saves for good.");
            Add(tab, "Game", {recipes, parts, paints, weapons, horde}).Look("unlock", "emerald");

            // Last, since Steam never takes an achievement back.
            auto* achievements = ForGood(Act("progress.unlocks.achievements", "Unlock All Achievements",
                                             "Every achievement on Steam",
                                             [] {
                                                 return Explain(game::trophies::UnlockAll(), "Unlocked", "",
                                                     "Already unlocked");
                                             },
                                             game::trophies::MissingUnlockAll),
                "Unlocks every achievement on Steam. Steam keeps them for good.");
            achievements->danger = true;
            Reads(achievements, game::trophies::Unlocked);
            Add(tab, "Steam", {achievements}).Look("trophy", "amber");
        }

        void AddCamps(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Camps");

            std::vector<std::string> names;
            for (const std::string_view name : game::camps::Labels())
                names.emplace_back(name);
            auto* camp = Pick(Make<Choice>("progress.camps.camp", "Camp", "The camp the rows below change", names));
            locks::Gameplay(camp, game::camps::MissingCamps);
            const auto chosen = [camp] { return static_cast<size_t>(camp->Index()); };

            auto* credits = ForGood(Act("progress.camps.add_credits", "Add 1,000 Credits", "At the chosen camp",
                                        [chosen] { return Explain(game::camps::AddCredits(chosen(), CampAmount)); },
                                        game::camps::MissingCredits),
                "Adds 1,000 credits at the chosen camp. This saves for good.");
            auto* trust = ForGood(Act("progress.camps.add_trust", "Add 1,000 Trust", "At the chosen camp",
                                      [chosen] { return Explain(game::camps::AddTrust(chosen(), CampAmount)); },
                                      game::camps::MissingTrust),
                "Adds 1,000 trust at the chosen camp. This saves for good.");
            auto* maxTrust = ForGood(Act("progress.camps.max_trust", "Max Trust", "Fills trust at the chosen camp",
                                         [chosen] { return Explain(game::camps::MaxTrust(chosen())); },
                                         game::camps::MissingMaxTrust),
                "Fills trust at the chosen camp. This saves for good.");
            // The chosen camp's credits and trust, once each in the header, since three buttons share them.
            auto* campCredits = Stat("progress.camps.credits", "Credits", [chosen] { return game::camps::Credits(chosen()); },
                game::camps::MissingCredits);
            auto* campTrust = Stat("progress.camps.trust", "Trust", [chosen] { return game::camps::Trust(chosen()); },
                game::camps::MissingTrust);
            Add(tab, "Camp", {camp, credits, trust, maxTrust})
                .Look("tent", "amber")
                .Show(campCredits, "coin")
                .Show(campTrust, "handshake");

            auto* everywhere = ForGood(Act("progress.camps.max_trust_all", "Max Trust at Every Camp", "Fills all five",
                                           [] { return Explain(game::camps::MaxTrustEverywhere()); },
                                           game::camps::MissingMaxTrust),
                "Fills trust at all five camps. This saves for good.");
            Reads(everywhere, game::camps::AtFullTrust);
            Add(tab, "Every Camp", {everywhere}).Look("handshake", "blue");
        }

        void AddMap(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Map");

            auto* reveal = ForGood(Act("progress.map.reveal", "Reveal Map", "Clears the fog over the map",
                                       [] { return Reason(game::map_reveal::Reveal()); }, game::map_reveal::Missing),
                "Clears the fog over the whole map. Places you finished stay off it. This saves for good.");
            auto* discover = ForGood(Act("progress.map.discover_all", "Discover All", "Ambush camps and NERO sites",
                                         [] {
                                             return Explain(game::discover::DiscoverAll(), "Discovered", "",
                                                 "Already discovered");
                                         },
                                         game::discover::Missing),
                "Marks every ambush camp and NERO site found, as if you rode past it. Nothing is cleared. Some icons "
                "show after you save and load. This saves for good.");
            Add(tab, "Map", {reveal, discover}).Look("map", "cyan");

            auto* checkpoints = ForGood(Act("progress.map.clear_checkpoints", "Clear All Checkpoints",
                                            "Every NERO checkpoint done",
                                            [] {
                                                const auto change = game::progress_clear::ClearCheckpoints();
                                                if (change.outcome != game::progress_clear::Outcome::Done)
                                                    return Explain(change.outcome);
                                                return Done(std::format("Finished {}", change.count));
                                            },
                                            game::progress_clear::MissingCheckpoints),
                "Marks every NERO checkpoint found, cleared and its injector taken, so the map counts it done. The "
                "injectors give no boost. The NERO Injectors rows do that. This saves for good.");
            Reads(checkpoints, game::completion::NeroCheckpoints);
            Add(tab, "NERO Checkpoints", {checkpoints}).Look("medkit", "rose");

            // One row per kind, the way the game counts them.
            std::vector<Feature*> kinds;
            const auto labels = game::collectibles::KindLabels();
            for (size_t kind = 0; kind < labels.size(); ++kind)
            {
                const std::string label(labels[kind]);
                auto* row = ForGood(Act(std::format("progress.map.collect_{}", Slug(label)), label, "Marks every one found",
                                        [kind] {
                                            return Explain(game::collectibles::CollectAll(kind), "Collected", "",
                                                "Already collected");
                                        },
                                        game::collectibles::MissingCollect),
                    "Marks every collectible of the kind as found, radio broadcasts included. It gives no XP. This saves "
                    "for good.");
                Reads(row, [kind] { return game::collectibles::Collected(kind); });
                kinds.push_back(row);
            }
            auto& collectibles = Add(tab, "Collectibles", {});
            collectibles.rows = std::move(kinds);
            collectibles.Look("cassette", "purple");
        }

        void AddStats(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Stats");
            Add(tab, "Story",
                {
                    Count("progress.stats.jobs_done", "Jobs Done", "Every kind of job you finished",
                        game::places_jobs::JobsDone, game::places_jobs::MissingJobs),
                    Count("progress.stats.world_completion", "World Completion", "How much of the map is done",
                        game::completion::WorldCompletion, game::completion::MissingCounts),
                }).Look("book", "blue");
            Add(tab, "World",
                {
                    Count("progress.stats.infestations", "Infestations", "Nests you burned", game::completion::Infestations,
                        game::completion::MissingCounts),
                    Count("progress.stats.ambush_camps", "Ambush Camps", "Ambush camps you took",
                        game::completion::AmbushCamps, game::completion::MissingCounts),
                    Count("progress.stats.hordes", "Hordes", "Hordes you wiped out", game::completion::Hordes,
                        game::completion::MissingCounts),
                    Count("progress.stats.camps_found", "Camps Found", "Camps you found", game::completion::CampsFound,
                        game::completion::MissingCounts),
                    Count("progress.stats.camp_jobs", "Camp Jobs", "Camp jobs you finished", game::completion::CampJobs,
                        game::completion::MissingCounts),
                }).Look("chart", "teal");
        }
    }

    void AddProgress()
    {
        auto& page = AddPage("Progress", "flag");
        AddDeacon(page);
        AddUnlocks(page);
        AddCamps(page);
        AddMap(page);
        AddStats(page);
    }
}
