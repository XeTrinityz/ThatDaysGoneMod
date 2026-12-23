#include "pages/pages.h"

#include "game/bike.h"
#include "game/bike_noise.h"
#include "game/bike_parts.h"
#include "game/bike_accents.h"
#include "game/bike_tune.h"
#include "pages/keys.h"
#include "pages/rows.h"
#include "xt/features/browser.h"
#include "xt/features/catalog.h"
#include "xt/features/ticker.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;

        bool NoDamage(bool on)
        {
            return game::bike::SetDamageEnabled(!on);
        }

        void AddRide(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Ride");

            Add(tab, "Summon",
                {
                    Act("bike.ride.summon", "Summon Bike", "Brings your bike to your side.",
                        [] { return game::bike::Summon() ? Done() : Failed("Bike can't come here."); },
                        game::bike::MissingSummon),
                }).Look("beacon", "blue");

            // Nitrous is topped up while it runs low. Nothing needs putting back when it turns off.
            auto* nitrous = Make<Toggle>("bike.ride.infinite_nitrous", "Infinite Nitrous", "Needs a nitrous part first.");
            nitrous->tick = [] { game::bike::FillNitrous(); };
            locks::Gameplay(nitrous, game::bike::MissingInfiniteNitrous);

            auto* fuel = Stat("bike.ride.fuel", "Fuel", game::bike::Fuel, game::bike::MissingRefuel);
            Add(tab, "Fuel and Ammo",
                {
                    Switch("bike.ride.infinite_fuel", "Infinite Fuel", "The tank stops draining.",
                        game::bike::SetInfiniteFuel, game::bike::MissingInfiniteFuel),
                    Act("bike.ride.refuel", "Refuel Now", "Fills the tank.",
                        [] { return game::bike::Refuel() ? Done() : Failed("No bike found."); },
                        game::bike::MissingRefuel),
                    Act("bike.ride.fill_saddlebags", "Fill Saddlebags", "Every ammo slot in your saddlebags.",
                        [] { return game::bike_tune::FillSaddlebags() ? Done() : Failed("No saddlebags found."); },
                        game::bike_tune::MissingFillSaddlebags),
                }).Look("jerrycan", "amber").Show(fuel, "fuel");

            auto* topSpeed = Scale("bike.ride.top_speed", "Top Speed", "Nitrous adds on top.", 0.5f, 3.0f, 0.1f, 1.0f, "x",
                game::bike_tune::SetTopSpeedScale, game::bike_tune::MissingTopSpeed);
            topSpeed->text = GameAtOne;
            Add(tab, "Speed",
                {
                    topSpeed,
                    nitrous,
                    Act("bike.ride.boost", "Boost Now", "A few seconds of boost, no nitrous.",
                        [] { return game::bike_tune::Boost() ? Done() : Failed("Not riding."); },
                        game::bike_tune::MissingBoost),
                }).Look("gauge", "rose");

            auto* health = Stat("bike.ride.health", "Bike Health", game::bike::Health, game::bike::MissingRepair);
            Add(tab, "Damage",
                {
                    Switch("bike.ride.no_damage", "No Bike Damage", "Crashes and hits don't hurt it.", NoDamage,
                        game::bike::MissingDamageToggle),
                    Switch("bike.ride.stay_on", "Stay on the Bike", "Crashes don't throw you off.",
                        game::bike::SetStayOnBike, game::bike::MissingStayOnBike),
                    Act("bike.ride.repair", "Repair Now", "Repairs your bike to full.",
                        [] { return game::bike::Repair() ? Done() : Failed("No bike found."); },
                        game::bike::MissingRepair),
                }).Look("wrench", "emerald").Show(health, "heart");

            Add(tab, "Stealth",
                {
                    Switch("bike.ride.silent", "Silent Bike", "Enemies can't hear your bike.", game::bike_noise::SetSilent,
                        game::bike_noise::MissingSilent),
                }).Look("mute", "purple");
        }

        using game::bike_parts::Row;

        // The glyph for a mechanic's slot, by the words in its name. The slots are read from the game, so a new one
        // falls back to the wrench.
        std::string SlotGlyph(std::string slot)
        {
            std::ranges::transform(slot, slot.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            constexpr std::pair<const char*, const char*> Words[] = {{"engine", "engine"}, {"exhaust", "exhaust"},
                {"tank", "fuel-tank"}, {"frame", "frame"}, {"wheel", "tyre"}, {"tire", "tyre"}, {"fork", "suspension"},
                {"suspension", "suspension"}, {"shock", "suspension"}, {"nitro", "nitrous"}, {"saddle", "saddlebag"},
                {"light", "headlight"}, {"handle", "handlebars"}};
            for (const auto& [word, glyph] : Words)
                if (slot.find(word) != std::string::npos)
                    return glyph;
            return "wrench";
        }

        // A list of what the mechanics sell. Read again about once a second while it's on screen, so Fitted and Owned
        // follow the bike.
        void AddShop(catalog::Page& page, const char* tabName, const char* id, const char* help,
            std::vector<browse::Category> kinds, browse::Action action, std::vector<Button*> extras, locks::Missing missing,
            const char* (*fit)(std::string_view), std::function<std::vector<browse::Entry>(Keys&)> build)
        {
            auto* shop = Make<Browser>(id, tabName, help);
            shop->categories = std::move(kinds);
            shop->extras = std::move(extras);
            static std::vector<std::unique_ptr<Keys>> allKeys;
            Keys* keys = allKeys.emplace_back(std::make_unique<Keys>()).get();
            action.run = [keys, fit](const browse::Entry& entry, int) -> browse::Outcome {
                const std::string key = keys->Find(entry.key);
                if (key.empty())
                    return {"It's gone.", true};
                const char* why = fit(key);
                return why ? browse::Outcome(why, true) : browse::Outcome();
            };
            shop->primary = std::move(action);
            catalog::AddBrowser(page, tabName, shop);
            locks::Gameplay(shop, missing);
            locks::Gameplay(shop->run, missing);

            ticker::WhileMenuOpen([shop, keys, build = std::move(build), last = std::chrono::steady_clock::time_point{}]() mutable {
                const auto now = std::chrono::steady_clock::now();
                if (!shop->Listed() || now - last < std::chrono::seconds(1) || !shop->Blocked().empty())
                    return;
                last = now;
                std::vector<browse::Entry> list;
                {
                    std::scoped_lock guard(keys->lock);
                    keys->text.clear();
                    list = build(*keys);
                }
                shop->Set(std::move(list));
            });
        }

        browse::Entry MakeEntry(const Row& row, Keys& keys, int category, std::string group, std::string glyph)
        {
            browse::Entry entry;
            entry.key = keys.Add(row.key);
            entry.name = row.label;
            entry.detail = row.value;
            entry.category = category;
            entry.group = std::move(group);
            entry.symbol = std::move(glyph);
            return entry;
        }

        void AddParts(catalog::Page& page)
        {
            auto* max = Act("bike.parts.max", "Max Bike", "The best part in every stat slot.",
                [] {
                    const auto result = game::bike_parts::MaxBike();
                    if (result.failure)
                        return Failed(result.failure);
                    return Done(result.fitted > 0 ? std::format("Fitted {} parts.", result.fitted) : std::string("Already maxed."));
                },
                game::bike_parts::MissingParts);
            max->confirm = "Fits the best part the mechanics sell in every slot that changes a stat. Looks and paint stay. "
                           "Saves for good.";
            auto* reset = Act("bike.parts.reset", "Reset Bike", "Stock parts and standard paint.",
                [] { return Reason(game::bike_parts::ResetBike()); }, game::bike_parts::MissingReset);
            reset->confirm = "Fits the stock parts and the standard paint again. Parts you own stay yours. Saves for good.";

            AddShop(page, "Parts", "bike.parts", "Every part the mechanics sell.",
                {{"Stats", "gauge", "rose"}, {"Looks", "sparkles", "purple"}},
                {"Fit", nullptr, 1, "Owns and fits this part. Free, with no trust needed. Saves for good.",
                    "Owns it and fits it, for free."},
                {max, reset}, game::bike_parts::MissingParts, game::bike_parts::Fit, [](Keys& keys) {
                    std::vector<browse::Entry> list;
                    for (const Row& row : game::bike_parts::Rows())
                        list.push_back(MakeEntry(row, keys, row.stats ? 0 : 1, row.slot, SlotGlyph(row.slot)));
                    return list;
                });
        }

        void AddPaint(catalog::Page& page)
        {
            using game::bike_parts::Paints;
            AddShop(page, "Paint", "bike.paint", "Every paint and decal they sell.",
                {{"Paint", "spray-can", "blue"}, {"Frame Paint", "frame", "teal"}, {"Tank Decals", "decal", "amber"}},
                {"Apply", nullptr, 1, "Unlocks and applies it. Free, with no trust needed. Saves for good.",
                    "Unlocks it and applies it, for free."},
                {}, game::bike_parts::MissingPaints, game::bike_parts::Fit, [](Keys& keys) {
                    const auto finishes = game::bike_parts::Finishes();
                    std::vector<Row> rows = game::bike_parts::PaintRows();
                    // Paint first, then frame paint and decals, each by finish, so the headings come in that order.
                    std::ranges::stable_sort(rows, [](const Row& a, const Row& b) {
                        return std::tuple(a.paint == Paints::None, a.paint, a.finish) <
                               std::tuple(b.paint == Paints::None, b.paint, b.finish);
                    });
                    std::vector<browse::Entry> list;
                    for (const Row& row : rows)
                    {
                        // One with no paint slot only shows under All.
                        const int category = row.paint == Paints::None ? -1 : static_cast<int>(row.paint) - 1;
                        // Each finish gets its own heading, like Matte Paint.
                        const bool finished = row.finish >= 0 && static_cast<size_t>(row.finish) < finishes.size();
                        list.push_back(MakeEntry(row, keys, category,
                            finished ? std::format("{} {}", finishes[static_cast<size_t>(row.finish)], row.slot) : row.slot,
                            category < 0 ? "spray-can" : ""));
                    }
                    return list;
                });
        }

        void AddAccents(catalog::Page& page)
        {
            AddShop(page, "Accents", "bike.accents", "The mechanic's custom accents.", {},
                {"Apply", nullptr, 1, "Unlocks this accent and puts it on your bike. It takes the tank decal's place.",
                    "Tank art in place of a decal."},
                {}, game::bike_accents::Missing, game::bike_accents::Fit, [](Keys& keys) {
                    std::vector<browse::Entry> list;
                    for (const auto& row : game::bike_accents::Rows())
                    {
                        const bool frame = std::string_view(row.heading) == "Frame Paint";
                        browse::Entry entry;
                        entry.key = keys.Add(row.key);
                        entry.name = row.label;
                        entry.detail = row.state;
                        entry.group = row.heading;
                        entry.category = -1;
                        entry.symbol = frame ? "frame" : "flame";
                        list.push_back(std::move(entry));
                    }
                    return list;
                });
        }
    }

    void AddBike()
    {
        auto& page = AddPage("Bike", "bike");
        AddRide(page);
        AddParts(page);
        AddPaint(page);
        AddAccents(page);
    }
}
