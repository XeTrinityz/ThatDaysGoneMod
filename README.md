# That Days Gone Mod

An in-game mod menu for Days Gone on PC. It works with keyboard and mouse or a controller, and nothing changes in the game until you turn a row on.

The menu runs on [xtkit](https://github.com/XeTrinityz/xtkit), the kit my mods share.

## What it does

The menu has a page for each part of the game.

- Player: Health, damage, stamina, focus, movement and stealth. The Camera tab has the field of view, a free camera, photo mode, the flashlight and Hide HUD. The Model tab turns Deacon into another character.
- Bike: Fuel, nitrous, damage and noise, Summon Bike, and every part, paint, decal and custom accent to fit.
- Weapons: Ammo, damage, auto aim, recoil, spread, sway, noise and durability.
- Items: Every item in the game with its own icon, to give or take away one at a time or a whole list at once. Refill or empty your supplies, keep them full, and craft for free.
- Travel: Go to your waypoint or objective, jump in any direction, save and name your own spots, and every place on the map grouped by storyline or kind.
- World: Time of day, the day count, difficulty, ambushes, road traffic and nearby enemies. The Markers tab shows enemies, hordes, nests, animals, supplies, weapons, set traps, plants and collectibles through walls.
- Progress: Level, XP, skills, camp trust and credits, the map, collectibles, and unlocks for guns, recipes, bike parts and paints.
- Settings: Layout, menu size and side, opacity, the open key and the controller options.

Most rows are switches, and turning one off puts the game back. Some rows are one-off actions. Anything that changes your save for good asks first.

Gameplay rows stay locked until a save is loaded. They also lock during a Horde Assault run so they can't touch your scores, and anything you had on comes back after the run.

## Requirements

- Days Gone on Steam. The mod was made for the build with `DaysGone.exe` at 81,800,264 bytes (PE timestamp `0x68754D46`). Other builds may work, and the log says what it could not find.
- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) x64. It comes in the zip as `winmm.dll`.
- DirectX 11, the game's default. I haven't tested the game with `-d3d12`.

## Install

1. Open the game folder. In Steam, right-click Days Gone, then Manage, then Browse local files.
2. Copy everything in the zip into `BendGame\Binaries\Win64`. You end up with `winmm.dll` next to `DaysGone.exe`, and `plugins\ThatDaysGoneMod.asi`.
3. Start the game.

If another mod already gave you an ASI loader, keep yours and copy only the `plugins` folder.

When you update, copy the new files over the old ones. Your settings stay.

## Controls

The menu has two layouts. Keyboard and mouse gets a window you click around in. A controller gets a sheet at the side of the screen. It follows whatever you used last, and Settings can pin one.

| Action | Keyboard | Controller |
|---|---|---|
| Open or close | F1 | Both sticks pressed in |
| Use the mouse in the menu | F2 | |
| Move | Arrow keys | D-pad |
| Change a value | Left, Right | D-pad left, right |
| Select or toggle | Enter | A |
| Back | Backspace | B |
| Previous or next tab | Page Up, Page Down | LB, RB |
| Reset a row | Delete | Y |
| A row's options | Space | X |

Delete and Space work in the controller layout. In the keyboard and mouse layout you use the mouse for those.

The game keeps running while the menu is open, so you can still move, look, shoot and ride. You can change the open key in Settings, and turn off opening with the sticks there too.

### Hotkeys

With keyboard and mouse, point at a switch, slider, choice or button, press B and then the key you want, like F3 or Shift + F3. You can also click the small keycap after its name. Backspace takes it off again. The key works with the menu open or closed, and a message says what it did. On a slider it goes between the normal value and yours.

## Settings and logs

Everything lives in `Win64\plugins\ThatDaysGoneMod`.

- `settings.toml` holds your settings and hotkeys. Delete it to go back to defaults.
- `logs\ThatDaysGoneMod.log` is this run. `logs\ThatDaysGoneMod.prev.log` is the run before.

When the game starts, the mod asks GitHub if there's a newer version and tells you if there is. It never downloads anything. Turn it off with Check for Updates in Settings, on the About tab.

## Reporting a problem

Send `ThatDaysGoneMod.log` from the run where it went wrong. If the game crashed or you restarted it, send `ThatDaysGoneMod.prev.log` too. The top of the log shows the game build and whether every part of the game the mod needs was found.

## Tested with

- Keyboard and mouse
- An Xbox controller with Steam Input turned on for Days Gone

PlayStation controllers and an Xbox controller with Steam Input turned off were not tested.

## Known limits

- Item icons only draw on DirectX 11. Without them an item shows the glyph for its kind.
- Hide HUD stays as you set it until the game shows the HUD itself, for example after some cutscenes. Toggle it again if that happens.
- Infinite Ammo is only turned off when you switch the row off. Quitting the game leaves it on your weapons. If the game saves that flag with your weapons, turn the row off before you save.

## Uninstall

Delete `winmm.dll`, `plugins\ThatDaysGoneMod.asi` and the `plugins\ThatDaysGoneMod` folder. Keep `winmm.dll` if another mod uses it.

## Building

You need Visual Studio 2022 or newer with the C++ desktop workload and its CMake tools. vcpkg comes with Visual Studio.

The mod builds on xtkit. Clone it into `external\xtkit`, or set `XTKIT_DIR` to a checkout you already have.

```
git clone https://github.com/XeTrinityz/xtkit.git external/xtkit
powershell -NoProfile -ExecutionPolicy Bypass -File dev/build.ps1 -Preset release
python external/xtkit/dev/pack.py
```

The zip is written to `dist`. `pack.py` needs `pefile` (`pip install pefile`).

## Credits

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) by ThirteenAG, MIT
- [Dear ImGui](https://github.com/ocornut/imgui), MIT
- [MinHook](https://github.com/TsudaKageyu/minhook), BSD 2-Clause
- [toml++](https://github.com/marzer/tomlplusplus), MIT
- [JSON for Modern C++](https://github.com/nlohmann/json), MIT
- [FreeType](https://freetype.org), FreeType License
- [Manrope](https://github.com/sharanda/manrope) and [Space Grotesk](https://github.com/floriankarsten/space-grotesk), SIL Open Font License

Their licence texts ship in `plugins\ThatDaysGoneMod\licenses`.

## License

All rights reserved. Free to download and use for yourself. Re-uploading, selling, modifying or reusing any of it needs
my permission. See `LICENSE`.
