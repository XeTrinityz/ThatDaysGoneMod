#include "pages/pages.h"

#include "game/items.h"
#include "game/items_browse.h"
#include "game/items_craft.h"
#include "game/items_empty.h"
#include "game/items_keep.h"
#include "game/items_sets.h"
#include "game/progress.h"
#include "pages/keys.h"
#include "pages/rows.h"
#include "xt/features/browser.h"
#include "xt/features/catalog.h"
#include "xt/features/ticker.h"

#include <chrono>
#include <format>
#include <memory>
#include <mutex>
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
            supplies.Look("crate", "emerald").Mode(mode);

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
            keep.Look("infinity", "blue");

            Add(tab, "Crafting",
                {
                    Switch("items.crafting.free", "Free Crafting", "Crafting and repairs cost nothing.",
                        game::items_craft::SetFreeCrafting, game::items_craft::MissingFreeCrafting),
                }).Look("hammer", "amber");
        }

        using Browsed = game::items_browse::Kind;

        struct Shelf
        {
            Browsed kind;
            browse::Category look;
        };

        // The Browse tab's categories, in the order of items_browse::Kind.
        const Shelf Shelves[] = {
            {Browsed::Weapons, {"Weapons", "rifle", "rose"}},
            {Browsed::Ammo, {"Ammo", "bullet", "amber"}},
            {Browsed::Throwables, {"Throwables", "molotov", "nitro"}},
            {Browsed::Supplies, {"Supplies", "medkit", "emerald"}},
            {Browsed::Materials, {"Materials", "hammer", "teal"}},
            {Browsed::Utility, {"Utility", "toolbox", "blue"}},
        };

        // A gun's condition in the game's colours for it, Junk to Special Forces. The last one is white, so it has none.
        constexpr const char* ConditionTones[] = {"", "emerald", "blue", "purple", "amber", ""};

        const char* MissingBrowse()
        {
            return game::items_browse::Missing(Browsed::Supplies);
        }

        const char* MissingStory()
        {
            return game::items_browse::Missing(Browsed::Story);
        }

        // The key says which kind the item is listed under, since Give and Remove look it up there.
        std::string KeyOf(Browsed kind, const std::string& key)
        {
            return std::format("{}|{}", static_cast<int>(kind), key);
        }

        struct Listed
        {
            Browsed kind;
            std::string key;
        };

        std::optional<Listed> ListedOf(Keys& keys, const browse::Entry& entry)
        {
            const std::string text = keys.Find(entry.key);
            const auto bar = text.find('|');
            if (bar == std::string::npos)
                return std::nullopt;
            return Listed{static_cast<Browsed>(std::stoi(text.substr(0, bar))), text.substr(bar + 1)};
        }

        // browse::Max is as many as fit, or all you hold, which the game code calls 0.
        int AmountOf(int count)
        {
            return count == browse::Max ? 0 : count;
        }

        browse::Outcome Changed(Keys& keys, const browse::Entry& entry, int amount, bool give)
        {
            const auto listed = ListedOf(keys, entry);
            if (!listed)
                return {"It's gone.", true};
            const char* why = give ? game::items_browse::Give(listed->kind, listed->key, amount)
                                   : game::items_browse::Remove(listed->kind, listed->key, amount);
            return why ? browse::Outcome(why, true) : browse::Outcome();
        }

        browse::Outcome ChangedAll(Keys& keys, const std::vector<browse::Entry>& shown, int amount, bool give)
        {
            int changed = 0;
            for (const auto& entry : shown)
                changed += Changed(keys, entry, amount, give).failed ? 0 : 1;
            if (changed == 0)
                return {give ? "Nothing to give." : "Nothing to remove.", true};
            return std::format("{} {} item{}.", give ? "Gave" : "Removed", changed, changed == 1 ? "" : "s");
        }

        // True when an icon is still loading, so the list is worth reading again soon.
        bool AddRows(Keys& keys, std::vector<browse::Entry>& list, Browsed kind, int category, const char* symbol = "")
        {
            bool waiting = false;
            for (auto& row : game::items_browse::Rows(kind))
            {
                browse::Entry entry;
                entry.key = keys.Add(KeyOf(kind, row.key));
                entry.name = std::move(row.label);
                entry.detail = std::move(row.value);
                entry.group = std::move(row.section);
                entry.category = category;
                entry.symbol = symbol;
                entry.state = row.owned ? 0 : 1;
                entry.tone = ConditionTones[row.condition >= 0 && row.condition <= 5 ? row.condition : 0];
                entry.texture = row.icon;
                waiting |= row.iconWaiting;
                list.push_back(std::move(entry));
            }
            return waiting;
        }

        // Reads the list once a second while the menu is open, and faster while the game still loads icons.
        void KeepListed(Browser* shelf, Keys* keys, std::function<bool(std::vector<browse::Entry>&)> build)
        {
            ticker::WhileMenuOpen([shelf, keys, build = std::move(build), last = std::chrono::steady_clock::time_point{},
                                      waiting = false]() mutable {
                const auto now = std::chrono::steady_clock::now();
                const auto wait = waiting ? std::chrono::milliseconds(200) : std::chrono::milliseconds(1000);
                if (now - last < wait || !shelf->Blocked().empty())
                    return;
                last = now;
                std::vector<browse::Entry> list;
                {
                    std::scoped_lock guard(keys->lock);
                    keys->text.clear();
                    waiting = build(list);
                }
                shelf->Set(std::move(list));
            });
        }

        Browser* MakeShelf(const char* tabName, const char* id, const char* help, Keys*& keys)
        {
            static std::vector<std::unique_ptr<Keys>> allKeys;
            keys = allKeys.emplace_back(std::make_unique<Keys>()).get();
            auto* shelf = Make<Browser>(id, tabName, help);
            shelf->states = {"Owned", "Missing"};
            return shelf;
        }

        void Shelve(catalog::Page& page, const char* tabName, Browser* shelf, locks::Missing missing)
        {
            catalog::AddBrowser(page, tabName, shelf);
            locks::Gameplay(shelf, missing);
            locks::Gameplay(shelf->run, missing);
            locks::Gameplay(shelf->runSecond, missing);
            for (Button* extra : shelf->extras)
                locks::Gameplay(extra, missing);
        }

        void AddBrowse(catalog::Page& page)
        {
            Keys* keys = nullptr;
            auto* shelf = MakeShelf("Browse", "items.browse", "Every item you can hold.", keys);
            for (const Shelf& each : Shelves)
                shelf->categories.push_back(each.look);
            shelf->primary = {"Give",
                [keys](const browse::Entry& entry, int count) { return Changed(*keys, entry, AmountOf(count), true); }, 10, "",
                "Guns go to the camp gun locker.", true};
            shelf->secondary = {"Remove",
                [keys](const browse::Entry& entry, int count) { return Changed(*keys, entry, AmountOf(count), false); }, 1,
                "", "Guns leave the camp gun locker."};
            shelf->bulk = {
                {"Give All Shown",
                    [keys](const std::vector<browse::Entry>& shown, int count) {
                        return ChangedAll(*keys, shown, AmountOf(count), true);
                    },
                    "Gives the count of every item the list shows. Guns go to the camp gun locker.",
                    "The count of every item shown."},
                {"Remove All Shown",
                    [keys](const std::vector<browse::Entry>& shown, int count) {
                        return ChangedAll(*keys, shown, AmountOf(count), false);
                    },
                    "Removes the count of every item the list shows. Guns leave the camp gun locker.",
                    "The count of every item shown."},
            };
            Shelve(page, "Browse", shelf, MissingBrowse);
            KeepListed(shelf, keys, [keys](std::vector<browse::Entry>& list) {
                bool waiting = false;
                for (int i = 0; i < static_cast<int>(std::size(Shelves)); ++i)
                    if (!game::items_browse::Missing(Shelves[i].kind))
                        waiting |= AddRows(*keys, list, Shelves[i].kind, i);
                return waiting;
            });
        }

        void AddStory(catalog::Page& page)
        {
            Keys* keys = nullptr;
            auto* shelf = MakeShelf("Story", "items.story", "Items missions give and take.", keys);
            // One at a time, and Remove takes every one you hold.
            shelf->primary = {"Give", [keys](const browse::Entry& entry, int) { return Changed(*keys, entry, 1, true); }, 1,
                "Gives one of this story item. Giving one early can confuse a mission.", "One of it. Can confuse a mission."};
            shelf->secondary = {"Remove", [keys](const browse::Entry& entry, int) { return Changed(*keys, entry, 0, false); },
                1, "Removes every one of this story item you hold. A mission that needs it can get stuck.",
                "Every one you hold."};
            Shelve(page, "Story", shelf, MissingStory);
            KeepListed(shelf, keys, [keys](std::vector<browse::Entry>& list) {
                return AddRows(*keys, list, Browsed::Story, -1, "book");
            });
        }
    }

    void AddItems()
    {
        auto& page = AddPage("Items", "backpack");
        AddSupplies(page);
        AddBrowse(page);
        AddStory(page);
    }
}
