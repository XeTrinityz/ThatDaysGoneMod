#include "pages/pages.h"

#include "game/items.h"
#include "game/items_craft.h"
#include "game/items_empty.h"
#include "game/items_keep.h"
#include "game/items_sets.h"
#include "game/progress.h"
#include "pages/rows.h"
#include "xt/features/catalog.h"

#include <format>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;
        using game::items::Kind;

        struct Stock
        {
            Kind kind;
            const char* id;
            const char* name;
            locks::Missing missing;
            const char* help;
            const char* emptyAsk;
        };

        // Each kind with what its refill does, in Ironhorse's words.
        constexpr Stock Stocks[] = {
            {Kind::Ammo, "ammo", "Ammo", game::items::MissingAmmo, "Every ammo type in reserve.",
                "Sets the reserve of every ammo type Refill Ammo fills to zero. Loaded clips stay."},
            {Kind::Throwables, "throwables", "Throwables", game::items::MissingThrown, "Throwables the item wheel takes.",
                "Sets every throwable Refill Throwables fills to zero."},
            {Kind::Distractions, "distractions", "Distractions", game::items::MissingThrown,
                "Distractions the item wheel takes.", "Sets every distraction Refill Distractions fills to zero."},
            {Kind::Traps, "traps", "Traps", game::items::MissingThrown, "Traps the item wheel takes.",
                "Sets every trap Refill Traps fills to zero."},
            {Kind::Meds, "meds", "Meds", game::items::MissingMeds, "Healing, stamina and focus items.",
                "Sets every item Refill Meds fills to zero."},
            {Kind::Materials, "materials", "Materials", game::items::MissingMaterials, "Everything on the Materials tab.",
                "Sets every entry of the Materials tab to zero."},
        };

        Result Filled(std::optional<int> count)
        {
            if (!count)
                return Failed("Not loaded yet.");
            if (*count <= 0)
                return Failed("Nothing to top up.");
            return Done(std::format("Topped up {}.", *count));
        }

        Result Emptied(std::optional<int> count)
        {
            if (!count)
                return Failed("Not loaded yet.");
            return *count > 0 ? Done(std::format("Emptied {}.", *count)) : Failed("Already empty.");
        }

        void AddSupplies(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Supplies");

            // What every row in the card does. Back to Refill every start, since emptying is the rare one.
            auto* mode = Make<Choice>("items.supplies.mode", "Mode", "Refill to what you carry, or empty.",
                std::vector<std::string>{"Refill", "Empty"});
            mode->saved = false;
            const auto emptying = [mode] { return mode->Index() == 1; };

            std::vector<Feature*> rows;
            // Each row asks first only while it empties.
            std::vector<std::pair<Button*, std::string>> questions;
            const auto add = [&](Button* row, std::string question) {
                questions.emplace_back(row, std::move(question));
                rows.push_back(row);
            };

            add(Act("items.supplies.all", "Everything", "Every kind below at once.",
                    [emptying] {
                        return emptying() ? Emptied(game::items_empty::EmptyAll()) : Filled(game::items::RefillAll());
                    },
                    game::items::MissingAny),
                "Empties every kind below at once.");
            for (const Stock& stock : Stocks)
            {
                auto* row = Act(std::format("items.supplies.{}", stock.id), stock.name, stock.help,
                    [kind = stock.kind, emptying] {
                        return emptying() ? Emptied(game::items_empty::Empty(kind)) : Filled(game::items::Refill(kind));
                    },
                    stock.missing);
                Reads(row, [kind = stock.kind] { return game::items_sets::Held(kind); });
                add(row, stock.emptyAsk);
            }
            auto* scrap = Act("items.supplies.scrap", "Scrap", "Your scrap.",
                [emptying] {
                    if (emptying())
                        return Emptied(game::progress::EmptyScrap());
                    return game::progress::FillScrap() ? Done() : Failed("Not loaded yet.");
                },
                game::progress::MissingScrap);
            Reads(scrap, game::progress::Scrap);
            add(scrap, "Sets your scrap to zero.");

            mode->changed = [mode, questions] {
                for (const auto& [row, question] : questions)
                    row->confirm = mode->Index() == 1 ? question : std::string();
            };
            locks::Gameplay(mode, game::items::MissingAny);

            auto& supplies = Add(tab, "Supplies", {});
            supplies.rows = std::move(rows);
            supplies.Look("package", "emerald").Mode(mode);

            // Topped up while they run low. Nothing needs putting back when they turn off.
            std::vector<Feature*> keeps;
            for (const Stock& stock : Stocks)
            {
                if (stock.kind == Kind::Ammo || stock.kind == Kind::Materials)
                    continue;
                auto* row = Make<Toggle>(std::format("items.keep.{}", stock.id), std::format("Keep {} Full", stock.name),
                    "Keeps them at what you can carry.");
                row->tick = [kind = stock.kind] { game::items_keep::Keep(kind); };
                locks::Gameplay(row, stock.missing);
                keeps.push_back(row);
            }
            auto& keep = Add(tab, "Keep Full", {});
            keep.rows = std::move(keeps);
            keep.Look("refresh", "blue");

            Add(tab, "Crafting",
                {
                    Switch("items.crafting.free", "Free Crafting", "Crafting and repairs cost nothing.",
                        game::items_craft::SetFreeCrafting, game::items_craft::MissingFreeCrafting),
                }).Look("hammer", "amber");
        }
    }

    void AddItems()
    {
        auto& page = AddPage("Items", "backpack");
        AddSupplies(page);
        Later(page, "Browse");
        Later(page, "Story");
    }
}
