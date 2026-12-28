# Kombat-War for the PC

The Unreal Engine 5.9 version. It uses the maps and the battle rules of the phone game. Fire in the enemy's turn, armour and wounds go further than on the phone, see `docs/PC_COMBAT.md`. The campaign is its own, see `docs/PC_CAMPAIGN.md`, and `docs/PC_CAMPAIGN_MAP.md` for the one that will replace it.

## The first time

1. Download [the game as a ZIP file](https://github.com/nikkochapman-oss/kombat-war/archive/refs/heads/frontline-3d.zip) (branch `frontline-3d`) and unpack it to a short folder on a fast drive with about 250 GB free, such as `C:\kombat-war`.
2. Double-click `pc\Setup-PC.bat`. If Windows warns about an unknown file, choose **More info > Run anyway**. It installs Git, the Epic Games Launcher and Visual Studio 2022 with the parts Unreal needs. Windows asks for permission a few times.
3. In the Epic Games Launcher: **Unreal Engine > Library > + > 5.9 > Install**. This is the long download.
4. Double-click `pc\Build-Game.bat`. It compiles the game, builds the village and opens it.
5. Press **Play** (Alt+P). The test battle begins in the village.
   - The view: WASD or the edge of the screen moves it, Q and E or the middle mouse button turn it, the wheel zooms.
   - Click one of your people or his line in the list, or press Tab for the next one. The white outline is how far he gets in this turn. Point at the ground to see the way and what it costs, and click to send him.
   - Click an enemy to take aim, read the chance, and click him again to fire. The buttons at the bottom are everything else he can do; the right mouse button gives up an aim.
   - Enter ends the turn. Space plays everything fast, and **Skip** jumps over the rest. The four buttons at the top right begin another mission.

To get the newest version later, close Unreal and double-click `pc\Update-Game.bat`. It fetches the changes, compiles and opens the game. If files in `pc\art` have changed, use `Update-Game.bat -Rebuild`, or **Tools > Kombat-War: build the village again** inside Unreal.

## What is where

| Folder | What |
| --- | --- |
| `KombatWar/Source/KombatRules` | The rules in plain C++, translated from `bf/core`. No Unreal in here, so they can be tested anywhere |
| `KombatWar/Source/KombatWar` | What the player sees and touches: camera, controls, later units and panels |
| `KombatWar/Content/Python` | Builds a whole battlefield inside Unreal from the files in `art` |
| `art/terrain` | Heights, ground layers, buildings, things, fields and trees of a map. Made by `node tools/export-maps.js` and `python3 tools/pc/terrain.py` |
| `art/textures`, `art/models` | Our own textures and models, made by `python3 tools/models/build.py` |
| `words` | Everything the player reads: equipment cards with their sources, people, the first morning, the campaign, radio and shouts, prisoners, names. `python3 pc/words/check.py` checks all of it |
| `test-battle` | One small battle to play in a browser, by the same C++ rules, to find out whether they are fun. A quick view that will be thrown away: `sh pc/test-battle/build.sh` makes it in `build/test-battle`, `smoke.py` plays it |
| `test-campaign` | The whole campaign to click through in a browser, on a phone too, with battles decided on paper. Another quick view: `sh pc/test-campaign/build.sh` makes it in `build/test-campaign`, `smoke.py` plays it to the end |
| `tests` | Checks that need no Unreal, see below |

Everything Unreal builds from `art` (levels, materials, imported models) is not kept in Git. Change the source files or the scripts, not the results.

## Checks without Unreal

- `kombat-campaigns`, built with the tests: the computer plays whole campaigns with every commander. Run it after any change of missions, prices or bonuses.
- `python3 pc/tests/check_names.py`: people and places in the C++ against those in `pc/words`. Run it after a change on either side.
- `kombat-district`: simple players play whole campaigns on the district map. Run it after any change there.
- `pc/tests`: replays recorded phone battles in the C++ rules and compares the state after every order. See `pc/tests/README.md`.
- `python3 pc/tests/check_unreal.py <Unreal source>/Engine`: reads our C++ against the real engine headers.
- `python3 pc/tests/check_python.py <Unreal source>/Engine`: runs the build scripts against every name the engine offers to Python.

Both need the public source of the engine (github.com/UnrealEngine/UnrealEngine, tag `5.9.0-release`), of which the headers are enough.
