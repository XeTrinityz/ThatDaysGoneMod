#include "pages/pages.h"

#include "game/bike.h"
#include "game/bike_noise.h"
#include "game/bike_tune.h"
#include "pages/rows.h"
#include "xt/features/catalog.h"

#include <string>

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
                }).Look("location", "blue");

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
                }).Look("fuel", "amber").Show(fuel, "fuel");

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
                }).Look("eye-off", "purple");
        }
    }

    void AddBike()
    {
        auto& page = AddPage("Bike", "bike");
        AddRide(page);
        Later(page, "Parts");
        Later(page, "Paint");
    }
}
