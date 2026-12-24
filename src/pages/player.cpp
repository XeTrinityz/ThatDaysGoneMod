#include "pages/pages.h"

#include "game/auto_aim.h"
#include "game/camera.h"
#include "game/camera_free.h"
#include "game/flashlight.h"
#include "game/hud.h"
#include "game/markers.h"
#include "game/player.h"
#include "game/player_grapple.h"
#include "game/player_model.h"
#include "game/player_move.h"
#include "game/player_rescue.h"
#include "game/player_vision.h"
#include "game/threats_stealth.h"
#include "pages/rows.h"
#include "sdk/looks.h"
#include "xt/features/browser.h"
#include "xt/features/catalog.h"
#include "xt/features/game.h"
#include "xt/input/held.h"

#include <cmath>
#include <format>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace tdgm::pages
{
    namespace
    {
        using namespace xt;
        using namespace xt::catalog;
        using game::flashlight::Beam;

        // The lowest field of view stands for the game's own.
        constexpr float GameFov = 59.0f;

        // Noclip and a Move Speed above 1x move Deacon by each frame's time, so they run from Frame rather than the
        // 20 Hz tick. Run that slow, they stutter.
        Toggle* noclip = nullptr;
        Slider* noclipSpeed = nullptr;
        Slider* moveSpeed = nullptr;

        void AddDeacon(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Deacon");

            Add(tab, "Damage",
                {
                    Switch("player.deacon.god_mode", "Invincibility", "You take no damage.", game::player::SetGodMode,
                        game::player::MissingGodMode),
                    Switch("player.deacon.half_damage", "Half Damage", "Every hit does half.",
                        game::player::SetHalfDamage, game::player::MissingHalfDamage),
                    Switch("player.deacon.no_fall_damage", "No Fall Damage", "Falls don't hurt. Kill zones do.",
                        game::player::SetNoFallDamage, game::player::MissingNoFallDamage),
                    Switch("player.deacon.auto_escape", "Auto Escape Grabs", "Breaks free of every grab.",
                        game::player_grapple::SetAutoEscape, game::player_grapple::MissingAutoEscape),
                }).Look("shield", "rose");

            auto* heal = Act("player.deacon.heal", "Heal Now", "Fills your health.",
                [] { return game::player::Heal() ? Done() : Failed("No player yet."); }, game::player::MissingHeal);
            auto* hurt = Act("player.deacon.hurt", "Lose a Quarter of Health", "So you can heal again. Never kills.",
                [] { return game::player::Hurt(0.25f) ? Done() : Failed("Already as low as it goes."); },
                game::player::MissingHeal);
            auto* kill = Act("player.deacon.kill", "Kill Deacon", "Reloads the last checkpoint.",
                [] { return game::player_rescue::KillDeacon() ? Done() : Failed("No player yet."); },
                game::player_rescue::MissingKill);
            kill->confirm = "Deacon dies on the spot and the game reloads the last checkpoint. Use it if a grab leaves "
                            "the screen black.";
            // Both health buttons act on the same number, so it shows once, in the card's header.
            auto* health = Stat("player.deacon.health", "Health", game::player::Health, game::player::MissingHeal);
            Add(tab, "Health", {heal, hurt, kill}).Look("heart", "emerald").Show(health, "heart");

            // Stamina and focus are topped up while they run low. Nothing needs putting back when they turn off.
            auto* stamina = Make<Toggle>("player.deacon.infinite_stamina", "Infinite Stamina", "Sprint and dodge forever.");
            stamina->tick = [] { game::player::FillStamina(); };
            locks::Gameplay(stamina, game::player::MissingStamina);
            auto* focus = Make<Toggle>("player.deacon.infinite_focus", "Infinite Focus", "Focus aim never runs out.");
            focus->tick = [] { game::player::FillFocus(); };
            locks::Gameplay(focus, game::player::MissingFocus);
            auto* vision = Scale("player.deacon.vision_range", "Survival Vision Range",
                "Survival Vision reaches further.", 1.0f, 5.0f, 0.5f, 1.0f, "x",
                game::player_vision::SetRangeScale, game::player_vision::MissingRange);
            vision->text = GameAtOne;
            Add(tab, "Survival", {stamina, focus, vision}).Look("binoculars", "amber");

            noclipSpeed = Scale("player.deacon.noclip_speed", "Noclip Speed", "How fast Noclip flies.", 5.0f, 60.0f,
                5.0f, 15.0f, " m/s", nullptr, game::player_move::MissingNoclip);
            noclip = Make<Toggle>("player.deacon.noclip", "Noclip", "Fly where the camera looks.");
            noclip->restore = [] { game::player_move::SetNoclip(false, 0.0f); };
            locks::Gameplay(noclip, game::player_move::MissingNoclip);
            moveSpeed = Scale("player.deacon.move_speed", "Move Speed", "Walk, run, sprint and crouch speed.", 0.5f, 5.0f,
                0.1f, 1.0f, "x", nullptr, game::player_move::MissingMoveSpeed);
            moveSpeed->restore = [] { game::player_move::SetMoveSpeed(1.0f); };
            moveSpeed->text = GameAtOne;
            Add(tab, "Movement",
                {
                    moveSpeed,
                    noclip,
                    noclipSpeed,
                }).Look("footsteps", "blue");

            Add(tab, "Stealth",
                {
                    Switch("player.deacon.invisible", "Invisible to Enemies", "Nothing sees or hears you.",
                        game::threats_stealth::SetInvisible, game::threats_stealth::MissingInvisible),
                    Switch("player.deacon.silent_footsteps", "Silent Footsteps", "Your steps make no noise.",
                        game::player::SetSilentFootsteps, game::player::MissingSilentFootsteps),
                }).Look("eye-off", "purple");
        }

        // In the order of looks::Kind.
        const browse::Category Models[] = {
            {"Deacon", "user", "blue"},
            {"Cast", "star", "amber"},
            {"Men", "users", "teal"},
            {"Women", "users", "purple"},
            {"Freakers", "skull", "rose"},
            {"Bodies", "ghost", "nitro"},
        };

        // The look a key stands for. A browser's 0 means nothing is selected, so keys start at 1.
        const sdk::looks::Look* ModelOf(uint64_t key)
        {
            return key > 0 && key <= std::size(sdk::looks::kLooks) ? &sdk::looks::kLooks[key - 1] : nullptr;
        }

        void AddModel(catalog::Page& page)
        {
            // On while Deacon wears a pick. It has no row, since Wear and Back to Deacon switch it.
            auto* custom = Make<Toggle>("player.model.custom", "Custom Model", "Wears your pick from the Model tab.");
            custom->saved = false;

            auto* shelf = Make<Browser>("player.model.browse", "Model", "Every character in the game.");
            shelf->categories.assign(std::begin(Models), std::end(Models));

            auto* keep = Make<Choice>("player.model.keep", "Keep After Restart", "Wears it again the next time you play.",
                std::vector<std::string>{"Off", "On"});
            keep->preference = true;
            locks::Gameplay(keep, game::player_model::Missing);
            shelf->picks.push_back(keep);

            // Remembers the picked look between runs.
            auto* back = Act("player.model.picked", "Back to Deacon", "Puts the game's own model back.", [custom] {
                if (!custom->On())
                    return Failed("He already is.");
                custom->Reset();
                return Done();
            }, game::player_model::Missing);
            back->saved = true;
            shelf->extras.push_back(back);
            shelf->primary = {"Wear", [custom, back](const browse::Entry& entry, int) -> browse::Outcome {
                const auto* look = ModelOf(entry.key);
                if (!look)
                    return {"It's gone.", true};
                if (const char* why = game::player_model::Wear(look->path))
                    return {why, true};
                custom->Load(true);
                back->Remember(std::string(look->path));
                return {};
            }, 1, "", "Deacon stays in it until you go back."};

            custom->tick = [back] { game::player_model::Keep(back->Remembered()); };
            custom->restore = [] { game::player_model::Restore(); };
            // ALL OFF comes through here too, so the next start doesn't bring the look back.
            custom->changed = [custom, back] {
                if (!custom->On())
                    back->Remember({});
            };
            locks::Gameplay(custom, game::player_model::Missing);

            AddBrowser(page, "Model", shelf);
            locks::Gameplay(shelf, game::player_model::Missing);
            locks::Gameplay(shelf->run, game::player_model::Missing);

            std::vector<browse::Entry> list;
            for (std::size_t i = 0; i < std::size(sdk::looks::kLooks); ++i)
            {
                const auto& look = sdk::looks::kLooks[i];
                browse::Entry entry;
                entry.key = i + 1;
                entry.name = look.name;
                entry.group = look.group;
                entry.tags = look.path;
                entry.category = static_cast<int>(look.kind);
                list.push_back(std::move(entry));
            }
            shelf->Set(std::move(list));

            // Jobs start after the settings are read.
            xt::game::Post([custom, keep, back] {
                if (keep->Index() == 0)
                    back->Remember({});
                else if (!back->Remembered().empty())
                    custom->Load(true);
            });
        }

        // Every row here is cosmetic, so it stays usable in Horde Assault.
        void AddCamera(catalog::Page& page)
        {
            auto& tab = AddTab(page, "Camera");

            auto* fov = Make<Slider>("player.camera.fov", "Field of View", "Wider or narrower view.", GameFov, 120.0f,
                1.0f, GameFov, "°");
            fov->text = [](float value) {
                return value <= GameFov ? std::string("Game") : std::format("{}°", static_cast<int>(std::lround(value)));
            };
            fov->tick = [fov] { game::camera::SetFov(fov->Value() <= GameFov ? 0.0f : fov->Value()); };
            fov->restore = [] { game::camera::SetFov(0.0f); };
            locks::Cosmetic(fov, game::camera::MissingFov);

            auto* freeCam = Make<Toggle>("player.camera.free_cam", "Free Camera", "Hold RT or E to rise, LT or Q to sink.");
            freeCam->saved = false;
            freeCam->tick = [] {
                using input::held::Trigger;
                const bool up = input::held::Key('E') || input::held::Pulled(Trigger::Right);
                const bool down = input::held::Key('Q') || input::held::Pulled(Trigger::Left);
                game::camera_free::SetFreeCam(true, up ? 1 : down ? -1 : 0);
            };
            freeCam->restore = [] { game::camera_free::SetFreeCam(false, 0); };
            locks::Cosmetic(freeCam, game::camera_free::MissingFreeCam);

            Add(tab, "View",
                {
                    fov,
                    freeCam,
                    Scale("player.camera.free_cam_speed", "Free Camera Speed", "How fast the free camera flies.", 0.25f,
                        5.0f, 0.25f, 1.0f, "x", game::camera_free::SetFreeCamSpeed,
                        game::camera_free::MissingFreeCamSpeed, true),
                    Act("player.camera.photo_mode", "Photo Mode", "Opens it, even where a mission won't.",
                        [] { return Reason(game::camera_free::TogglePhotoMode()); }, game::camera_free::MissingPhotoMode,
                        true),
                }).Look("camera", "cyan");

            const auto beam = [](const char* id, const char* label, const char* help, float min, float max, Beam which) {
                auto* row = Make<Slider>(id, label, help, min, max, 0.25f, 1.0f, "x");
                row->tick = [row, which] { game::flashlight::SetScale(which, row->Value()); };
                row->restore = [which] { game::flashlight::SetScale(which, 1.0f); };
                locks::Cosmetic(row, game::flashlight::MissingFlashlight);
                return row;
            };
            Add(tab, "Flashlight",
                {
                    beam("player.camera.flashlight_brightness", "Brightness", "How bright your flashlight is.", 0.25f, 5.0f,
                        Beam::Brightness),
                    beam("player.camera.flashlight_width", "Beam Width", "How wide the beam is.", 0.5f, 3.0f, Beam::Width),
                    beam("player.camera.flashlight_reach", "Reach", "How far the beam reaches.", 0.5f, 1.5f, Beam::Reach),
                }).Look("flashlight", "amber");

            Add(tab, "HUD",
                {
                    Switch("player.camera.hide_hud", "Hide HUD", "Hides the HUD. Menus still show.", game::hud::SetHidden,
                        game::hud::MissingHideHud, true),
                }).Look("monitor", "teal");
        }
    }

    void Frame()
    {
        if (noclip && noclip->On() && noclip->Blocked().empty())
            game::player_move::SetNoclip(true, noclipSpeed->Value());
        if (moveSpeed && !moveSpeed->IsDefault() && moveSpeed->Blocked().empty())
            game::player_move::SetMoveSpeed(moveSpeed->Value());
        game::markers::Update();
        game::auto_aim::Frame();
    }

    void AddPlayer()
    {
        auto& page = AddPage("Player", "user");
        AddDeacon(page);
        AddModel(page);
        AddCamera(page);
    }
}
