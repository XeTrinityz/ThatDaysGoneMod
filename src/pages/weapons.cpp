#include "pages/pages.h"

#include "game/auto_aim.h"
#include "game/combat.h"
#include "game/combat_damage.h"
#include "game/weapons.h"
#include "game/weapons_aim.h"
#include "game/weapons_clip.h"
#include "game/weapons_durability.h"
#include "game/weapons_fire.h"
#include "game/weapons_handling.h"
#include "game/weapons_sway.h"
#include "pages/rows.h"
#include "xt/features/catalog.h"

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;
    }

    void AddWeapons()
    {
        auto& page = AddPage("Weapons", "crosshair");
        auto& tab = AddTab(page, "Weapons");

        Add(tab, "Ammo",
            {
                Switch("weapons.infinite_ammo", "Infinite Ammo", "Spare ammo never runs out.",
                    game::weapons::SetInfiniteAmmo, game::weapons::MissingInfiniteAmmo),
                Switch("weapons.infinite_clip", "Infinite Clip", "The magazine never empties.",
                    game::weapons_clip::SetInfiniteClip, game::weapons_clip::MissingInfiniteClip),
            }).Look("magazine", "amber");

        Add(tab, "Damage",
            {
                Switch("weapons.one_hit_kill", "One Hit Kill", "Any hit kills. Not horde members.",
                    game::combat::SetOneHitKill, game::combat::MissingOneHitKill),
                Scale("weapons.damage_multiplier", "Damage Multiplier", "More damage. Not to horde members.", 1.0f, 10.0f, 0.5f, 1.0f, "x",
                    game::combat_damage::SetDamageScale, game::combat_damage::MissingDamageScale),
            }).Look("swords", "rose");

        auto* spread = Switch("weapons.no_spread", "No Spread", "Shots go dead centre.",
            game::weapons_handling::SetNoSpread, game::weapons_handling::MissingNoSpread);
        auto* aim = Make<Toggle>("weapons.auto_aim", "Auto Aim", "Aiming on foot locks onto the head.");
        auto* reach = Make<Slider>("weapons.auto_aim_reach", "Reach", "How far off the crosshair it grabs.", 5.0f, 90.0f,
            5.0f, 30.0f, " deg");
        aim->options = {reach};
        // A locked shot has to land, so it takes the spread away too, unless No Spread already has.
        aim->tick = [spread, reach] {
            game::auto_aim::Update(reach->Value());
            if (!spread->On())
                game::weapons_handling::SetNoSpread(true);
        };
        aim->restore = [spread] {
            game::auto_aim::Stop();
            if (!spread->On())
                game::weapons_handling::SetNoSpread(false);
        };
        locks::Gameplay(aim, game::auto_aim::Missing);

        Add(tab, "Handling",
            {
                aim,
                Switch("weapons.no_recoil", "No Recoil", "Guns don't kick when you fire.",
                    game::weapons_handling::SetNoRecoil, game::weapons_handling::MissingNoRecoil),
                spread,
                Switch("weapons.no_sway", "No Sway", "Sights hold still while you aim.",
                    game::weapons_sway::SetNoSway, game::weapons_sway::MissingNoSway),
                Switch("weapons.bike_lock_on", "Perfect Lock-On", "Locked shots from the bike always hit.",
                    game::weapons_aim::SetPerfectLockOn, game::weapons_aim::MissingPerfectLockOn),
                Scale("weapons.rapid_fire", "Rapid Fire", "Faster fire. Semi-auto stays semi.", 1.0f, 5.0f, 0.5f, 1.0f, "x",
                    game::weapons_fire::SetRapidFire, game::weapons_fire::MissingRapidFire),
                Scale("weapons.reload_speed", "Reload Speed", "Reloads play faster.", 1.0f, 5.0f, 0.5f, 1.0f, "x",
                    game::weapons_fire::SetReloadSpeed, game::weapons_fire::MissingReloadSpeed),
            }).Look("rifle", "blue");

        Add(tab, "Durability",
            {
                Switch("weapons.infinite_durability", "Infinite Weapon Durability", "Melee never breaks, guns never wear.",
                    game::weapons_durability::SetInfiniteDurability,
                    game::weapons_durability::MissingInfiniteDurability),
                Switch("weapons.infinite_suppressor", "Infinite Suppressor Durability", "Suppressors never wear out.",
                    game::weapons::SetInfiniteSuppressor, game::weapons::MissingInfiniteSuppressor),
            }).Look("toolbox", "emerald");

        Add(tab, "Stealth",
            {
                Switch("weapons.silent", "Silent Weapons", "Enemies can't hear your shots.",
                    game::weapons::SetSilentWeapons, game::weapons::MissingSilentWeapons),
            }).Look("silencer", "purple");
    }
}
