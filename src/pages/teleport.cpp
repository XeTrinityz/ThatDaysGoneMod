#include "pages/pages.h"

#include "game/places.h"
#include "game/teleport.h"
#include "pages/keys.h"
#include "pages/rows.h"
#include "xt/features/browser.h"
#include "xt/features/catalog.h"
#include "xt/features/ticker.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <functional>
#include <mutex>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <charconv>
#include <format>
#include <memory>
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
        using game::teleport::Place;

        constexpr int SlotCount = 10;
        constexpr std::array JumpMetres{10.0f, 25.0f, 50.0f, 100.0f};

        Toggle* bringBike = nullptr;

        bool BringBike()
        {
            return bringBike && bringBike->On();
        }

        const char* MissingWaypoint()
        {
            const char* reason = game::teleport::MissingTeleport();
            return reason ? reason : game::teleport::MissingWaypoint();
        }

        const char* MissingMission()
        {
            const char* reason = game::teleport::MissingTeleport();
            return reason ? reason : game::teleport::MissingMission();
        }

        const char* MissingLanding()
        {
            const char* reason = game::teleport::MissingTeleport();
            return reason ? reason : game::teleport::MissingLanding();
        }

        const char* MissingAim()
        {
            const char* reason = MissingLanding();
            return reason ? reason : game::teleport::MissingAim();
        }

        // A saved spot, kept as "x y z yaw;name" with the place in the game's centimetres. Only a slot with a place in it
        // can have a name.
        struct Spot
        {
            std::optional<Place> place;
            std::string name;
        };

        std::optional<Place> ParsePlace(std::string_view text)
        {
            std::array<float, 4> values{};
            const char* at = text.data();
            const char* end = text.data() + text.size();
            for (float& value : values)
            {
                while (at < end && *at == ' ')
                    ++at;
                const auto [next, error] = std::from_chars(at, end, value);
                if (error != std::errc())
                    return std::nullopt;
                at = next;
            }
            return Place{values[0], values[1], values[2], values[3]};
        }

        Spot Read(std::string_view line)
        {
            const size_t split = line.find(';');
            Spot spot;
            spot.place = ParsePlace(line.substr(0, split));
            if (split != std::string_view::npos)
                spot.name = std::string(line.substr(split + 1));
            return spot;
        }

        std::string Write(const Spot& spot)
        {
            if (!spot.place)
                return {};
            std::string line = std::format("{:.1f} {:.1f} {:.1f} {:.1f}", spot.place->x, spot.place->y, spot.place->z,
                spot.place->yaw);
            if (!spot.name.empty())
                line += ";" + spot.name;
            return line;
        }

        using game::places::Kind;
        using game::places::Marker;

        // Each kind's heading, in the order of Kind.
        constexpr const char* KindNames[] = {"Story", "Job Givers", "Camp Jobs", "Camps", "Safehouses and Camp Sites",
            "NERO Checkpoints", "NERO Research Sites", "Infestations", "Ambush Camps", "Bunkers",
            "Nearby Historical Markers", "Nearby Fuel"};
        static_assert(std::size(KindNames) == static_cast<size_t>(Kind::Fuel) + 1);

        // Each kind's glyph, in the order of Kind.
        constexpr const char* KindSymbols[] = {"book", "chat", "clipboard", "tent", "cabin", "medkit", "flask", "hive",
            "trap", "bunker", "signpost", "fuel"};
        static_assert(std::size(KindSymbols) == std::size(KindNames));

        // The storylines and their titles only exist in the game, so they take these in the game's order and
        // neighbours differ. None of them stands for a kind.
        constexpr const char* StorylineSymbols[] = {"campfire", "radio", "wolf", "helicopter", "envelope", "skull",
            "binoculars", "storm", "key", "medal", "microphone", "moon", "footsteps", "flame", "handshake", "calendar",
            "road", "compass"};

        // A job on a place keeps the story kind while the place has no marker of its own, so only its name tells.
        constexpr std::pair<std::string_view, Kind> TellingNames[] = {{"Infestation", Kind::Infestation},
            {"NERO Checkpoint", Kind::Checkpoint}, {"NERO Research", Kind::ResearchSite}, {"Ambush Camp", Kind::AmbushCamp}};

        const char* SymbolOf(const Marker& marker)
        {
            Kind kind = marker.kind;
            if (kind == Kind::Story)
                for (const auto& [text, told] : TellingNames)
                    if (marker.name.find(text) != std::string::npos)
                        kind = told;
            if (kind == Kind::Story && !marker.storyline.empty())
                return StorylineSymbols[marker.storylineOrder % std::size(StorylineSymbols)];
            return KindSymbols[static_cast<size_t>(kind)];
        }

        const char* MissingPlaces()
        {
            const char* reason = game::teleport::MissingTeleport();
            return reason ? reason : game::places::Missing();
        }

        bool IsJob(Kind kind)
        {
            return kind < Kind::Camp;
        }

        std::string Distance(float metres)
        {
            return metres < 1000.0f ? std::format("{:.0f} m", metres) : std::format("{:.1f} km", metres / 1000.0f);
        }

        // A list of places to go, refreshed from the map about once a second while the menu is open.
        Browser* AddPlaces(catalog::Page& page, const char* tabName, const char* id, std::vector<browse::Category> kinds,
            std::function<std::vector<browse::Entry>(const std::vector<Marker>&, Keys&)> build)
        {
            auto* places = Make<Browser>(id, tabName, "Takes you to a place on the map.");
            places->categories = std::move(kinds);
            places->columns = {{"Distance", " m", Distance}};
            static std::vector<std::unique_ptr<Keys>> allKeys;
            Keys* keys = allKeys.emplace_back(std::make_unique<Keys>()).get();
            places->primary = {"Go",
                [keys](const browse::Entry& entry, int) -> browse::Outcome {
                    const std::string key = keys->Find(entry.key);
                    if (key.empty())
                        return {"That place is gone.", true};
                    const char* why = game::places::Go(key, BringBike());
                    return why ? browse::Outcome(why, true) : browse::Outcome();
                },
                1, "", "Takes you there."};
            catalog::AddBrowser(page, tabName, places);
            // Closest first, as Ironhorse had it.
            if (places->sort)
                places->sort->Pick(2);
            locks::Gameplay(places, MissingPlaces);
            locks::Gameplay(places->run, MissingPlaces);

            ticker::WhileMenuOpen([places, keys, build, last = std::chrono::steady_clock::time_point{}]() mutable {
                const auto now = std::chrono::steady_clock::now();
                if (now - last < std::chrono::seconds(1) || !places->Blocked().empty())
                    return;
                last = now;
                std::vector<browse::Entry> list;
                {
                    std::scoped_lock guard(keys->lock);
                    keys->text.clear();
                    list = build(game::places::Markers(), *keys);
                }
                places->Set(std::move(list));
            });
            return places;
        }

        browse::Entry MakeEntry(const Marker& marker, Keys& keys, int category, std::string group)
        {
            browse::Entry entry;
            entry.key = keys.Add(marker.key);
            entry.name = marker.name.empty() ? std::string("Unnamed place") : marker.name;
            entry.category = category;
            entry.values[0] = marker.metres;
            entry.symbol = SymbolOf(marker);
            entry.group = std::move(group);
            return entry;
        }

        void AddStory(catalog::Page& page)
        {
            AddPlaces(page, "Story", "teleport.story",
                {{"Story", "book", "amber"}, {"Job Givers", "chat", "blue"}, {"Camp Jobs", "clipboard", "emerald"}},
                [](const std::vector<Marker>& markers, Keys& keys) {
                    std::vector<const Marker*> picked;
                    for (const Marker& marker : markers)
                        if (IsJob(marker.kind) || !marker.storyline.empty())
                            picked.push_back(&marker);
                    // Storylines first in the game's order, then the job kinds, so the headings come in that order.
                    std::ranges::sort(picked, [](const Marker* a, const Marker* b) {
                        return std::tuple(a->storyline.empty(), a->storylineOrder, a->kind, a->metres) <
                               std::tuple(b->storyline.empty(), b->storylineOrder, b->kind, b->metres);
                    });
                    std::vector<browse::Entry> list;
                    for (const Marker* marker : picked)
                    {
                        // Every place of a storyline counts as Story, whatever kind of marker it is.
                        const int category = IsJob(marker->kind) ? static_cast<int>(marker->kind) : 0;
                        list.push_back(MakeEntry(*marker, keys, category,
                            marker->storyline.empty() ? KindNames[static_cast<size_t>(marker->kind)] : marker->storyline));
                    }
                    return list;
                });
        }

        void AddMap(catalog::Page& page)
        {
            std::vector<browse::Category> kinds;
            constexpr const char* Tones[] = {"amber", "emerald", "rose", "purple", "rose", "amber", "blue", "teal", "amber"};
            for (size_t kind = static_cast<size_t>(Kind::Camp); kind < std::size(KindNames); ++kind)
            {
                const size_t at = kind - static_cast<size_t>(Kind::Camp);
                kinds.push_back({KindNames[kind], KindSymbols[kind], Tones[at]});
            }
            AddPlaces(page, "Places", "teleport.places", std::move(kinds),
                [](const std::vector<Marker>& markers, Keys& keys) {
                    std::vector<browse::Entry> list;
                    for (size_t kind = static_cast<size_t>(Kind::Camp); kind < std::size(KindNames); ++kind)
                        for (const Marker& marker : markers)
                            if (static_cast<size_t>(marker.kind) == kind)
                                list.push_back(MakeEntry(marker, keys, static_cast<int>(kind - static_cast<size_t>(Kind::Camp)),
                                    KindNames[kind]));
                    return list;
                });
        }

        void AddQuick(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Quick");

            // First, so it's easy to set before using the rows below. Nothing to tick, the rows read it.
            bringBike = Make<Toggle>("teleport.quick.bring_bike", "Bring Bike", "On foot, your bike comes with you.", true);
            locks::Gameplay(bringBike, game::teleport::MissingTeleport);
            Add(tab, "Options", {bringBike}).Look("bike", "blue");

            Add(tab, "Go To",
                {
                    Act("teleport.quick.waypoint", "Go to Waypoint", "The marker you set on the map.",
                        [] { return game::teleport::GoToWaypoint(BringBike()) ? Done() : Failed("No marker set."); },
                        MissingWaypoint),
                    Act("teleport.quick.objective", "Go to Objective", "The objective you're tracking.",
                        [] {
                            return game::teleport::GoToMissionMarker(BringBike()) ? Done() : Failed("No objective marker.");
                        },
                        MissingMission),
                    Act("teleport.quick.aim", "Go to Aim Point", "Where the camera looks, up to 1 km.",
                        [] { return game::teleport::GoToAimPoint(BringBike()) ? Done() : Failed("Nothing in reach."); },
                        MissingAim),
                    // Last of the go rows, since it undoes any of them, and any jump too.
                    Act("teleport.quick.back", "Return to Last Spot", "Again to swap back.",
                        [] { return game::teleport::GoBack(BringBike()) ? Done() : Failed("Nowhere to go back to."); },
                        MissingLanding),
                }).Look("compass", "emerald");

            auto* distance = Make<Choice>("teleport.quick.jump_distance", "Jump Distance", "How far each jump goes.",
                std::vector<std::string>{"10 m", "25 m", "50 m", "100 m"}, 1);
            distance->saved = false;
            locks::Gameplay(distance, MissingLanding);
            const auto metres = [distance] { return JumpMetres[static_cast<size_t>(distance->Index())]; };
            Add(tab, "Jump",
                {
                    distance,
                    Act("teleport.quick.jump_forward", "Jump Forward", "Lands you on the ground ahead.",
                        [metres] {
                            game::teleport::JumpForward(metres(), BringBike());
                            return Done();
                        },
                        MissingLanding),
                    Act("teleport.quick.jump_back", "Jump Backward", "Back, still facing the same way.",
                        [metres] {
                            game::teleport::JumpBackward(metres(), BringBike());
                            return Done();
                        },
                        MissingLanding),
                    Act("teleport.quick.jump_up", "Jump Up", "Onto the next roof or ledge above.",
                        [metres] {
                            return game::teleport::JumpUp(metres(), BringBike()) ? Done() : Failed("No ground above.");
                        },
                        MissingLanding),
                    Act("teleport.quick.jump_down", "Jump Down", "To the next ground below.",
                        [metres] {
                            return game::teleport::JumpDown(metres(), BringBike()) ? Done() : Failed("No ground below.");
                        },
                        MissingLanding),
                }).Look("jump", "amber");
        }

        void AddSaved(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Saved");

            std::vector<std::string> names;
            for (int i = 1; i <= SlotCount; ++i)
                names.push_back(std::format("Slot {}", i));
            auto* target = Make<Choice>("teleport.saved.save_to", "Save To", "The slot Save Here writes to.", names);
            target->saved = false;
            locks::Gameplay(target, game::teleport::MissingTeleport);

            // The ids are settings keys, so each slot keeps its place for good.
            static std::vector<Button*> slots;
            std::vector<Feature*> rows;
            // Save To lists the slots by the names they have now. Render thread, where names change.
            const auto relist = [target] {
                std::vector<std::string> list;
                for (const Button* slot : slots)
                    list.push_back(slot->Label());
                target->SetOptions(std::move(list));
            };
            for (int i = 1; i <= SlotCount; ++i)
            {
                const std::string plain = std::format("Slot {}", i);
                auto self = std::make_shared<Button*>(nullptr);
                auto* slot = Act(std::format("teleport.saved.slot_{}", i), plain, "Takes you to this saved place.",
                    [self] {
                        const auto place = Read((*self)->Remembered()).place;
                        if (!place)
                            return Failed("Nothing saved here.");
                        return game::teleport::Go(*place, BringBike()) ? Done() : Failed("Can't go there now.");
                    },
                    game::teleport::MissingTeleport);
                *self = slot;
                slot->saved = true;
                // Metres, which read better than the game's centimetres.
                slot->value = [slot] {
                    const auto place = Read(slot->Remembered()).place;
                    return place ? std::format("{:.0f}, {:.0f}", place->x / 100.0f, place->y / 100.0f) : std::string("Empty");
                };
                // The name the player gave it, once the settings file is read and after every change.
                slot->changed = [slot, plain, relist] {
                    // A name left on an empty slot by an older build goes, so it can't come back.
                    const Spot spot = Read(slot->Remembered());
                    if (!spot.place && !slot->Remembered().empty())
                        slot->Remember({});
                    slot->SetLabel(spot.place && !spot.name.empty() ? spot.name : plain);
                    relist();
                };
                auto* rename = Make<TextField>(std::format("teleport.saved.slot_{}.rename", i), "Rename",
                    "Empty puts back the slot's number.", [slot] { return Read(slot->Remembered()).name; },
                    [slot, plain, relist](std::string text) {
                        Spot spot = Read(slot->Remembered());
                        spot.name = std::move(text);
                        slot->Remember(Write(spot));
                        slot->SetLabel(spot.name.empty() ? plain : spot.name);
                        relist();
                    });
                rename->blank = true;
                auto* clear = Make<Button>(std::format("teleport.saved.slot_{}.clear", i), "Clear",
                    "Forgets the place and its name.", [slot, plain, relist] {
                        slot->Remember({});
                        slot->SetLabel(plain);
                        relist();
                    });
                // Nothing to rename or clear until a place is saved.
                const auto empty = [slot] { return !Read(slot->Remembered()).place; };
                rename->hidden = empty;
                clear->hidden = empty;
                slot->options = {rename, clear};
                slots.push_back(slot);
                rows.push_back(slot);
            }

            auto* save = Act("teleport.saved.save_here", "Save Here", "Saves where you stand to the slot.", [target] {
                const auto place = game::teleport::Here();
                if (!place)
                    return Failed("No player yet.");
                Button* slot = slots[static_cast<size_t>(target->Index())];
                // A named slot keeps its name.
                Spot spot = Read(slot->Remembered());
                spot.place = place;
                slot->Remember(Write(spot));
                return Done(std::format("Saved to {}.", slot->LabelCopy()));
            }, game::teleport::MissingTeleport);
            Add(tab, "Save", {target, save}).Look("pin", "blue");

            auto& saved = Add(tab, "Saved Places", {});
            saved.rows = std::move(rows);
            saved.Look("bookmark", "purple");
        }
    }

    void AddTeleport()
    {
        auto& page = AddPage("Teleport", "map-pin");
        AddQuick(page);
        AddStory(page);
        AddMap(page);
        AddSaved(page);
    }
}
