# Kombat-War

Turn-based tactics with named soldiers, set in the war in Ukraine. Jagged Alliance 3 is the model. Two versions live here:

- `bf/`, `battlefield.html`, `sw.js`: the phone game in JavaScript. It stays exactly as it is.
- `pc/`: the PC version for Unreal Engine 5.9, the only one being worked on. Start with `pc/README.md`, then the docs in `docs/PC_*.md`.

If there is a file `PLAN.md` in this folder, it is the whole plan with all of the owner's decisions, and it is binding. It stays out of Git because this repository is public.

## The owner

He knows the subject better than any source, is new to Unreal, and wants short answers in plain words. Do the work, then say what changed and what he should look at. When something fails, find the reason yourself in the logs below before asking him.

## Two Claudes work on this

One runs on the owner's PC, where Unreal is, the other in the cloud without Unreal. They meet on the branch `frontline-3d`.

| Where | Owns |
| --- | --- |
| PC | `pc/KombatWar/Source/KombatWar`, `Content/Python`, `Config`, `pc/*.ps1`, `pc/*.bat`: everything that has to be seen running in Unreal |
| Cloud | `pc/KombatWar/Source/KombatRules`, `pc/tests`, `pc/words`, `tools`, `pc/art`, `docs`: rules, enemy, campaign, models, texts |

A change on the other side's ground is fine if it is small and needed: say so in the commit message. Pull with rebase before every push, push small steps, and never force. `frontline-3d` only.

If the folder came from a ZIP file and has no `.git`, make it a clone without losing what Unreal has built:

```
git init
git remote add origin https://github.com/nikkochapman-oss/kombat-war.git
git fetch origin frontline-3d
git checkout -f -B frontline-3d origin/frontline-3d
```

## Building on the PC

- `pc/Build-Game.bat` finds Unreal, compiles, builds the village and opens the editor. Close Unreal first. `-Rebuild` builds the village again.
- Levels, materials and imported models are made by `Content/Python/build_map.py` from `pc/art`. They are not in Git. Change the script or the source files, never the results.
- Logs: `pc/KombatWar/Saved/Logs/*.log` (the ones with "backup" are older runs), and `%LOCALAPPDATA%\UnrealBuildTool\Log.txt` for the compiler. After a failure `pc/What-went-wrong.txt` holds the important lines of both.

**State on 27 December 2026:** everything compiles on the owner's PC, and the village builds there and has been seen in Unreal, from the game's camera at every zoom level: a grey day (a golden evening is the second light), worn ground, dull grass in tufts, dry crops, a grey paved road with cracks and faint wheel tracks. The ten finished buildings stand at their places as `ABuilding`, whose roof and upper storeys can be taken away (`LookInto`); nothing does so yet, because the rules let nobody into a house. The nine looks of the three vehicles stand in a level of their own, `Vehicles`, as `AVehicle` with the material of `docs/PC_VEHICLES.md`; nothing turns their joints yet, and no battle has one of them. Grass and crops are drawn up to 350 m, so that they stand in the furthest view. In the editor's small game window the village runs at 93 to 110 frames a second at every zoom level. Unreal makes one part of each plant model on each piece of the land in view and goes through all of them in every frame, so the land is cut into 320 pieces and not 1280 (`land.SECTIONS`); with 1280 it ran at 64 to 78. Without any plants the same window gives about 100, so nothing else was changed, and three sunflowers still stand on each spot.

Known and left open:
- Unreal works out the normals of every model again on import. Only grass, wheat and the finished buildings keep those of their files (`own_normals` in `kombat/models.py`); trees, sunflowers and the plain houses do not.
- The strip of grass in the middle of a dirt road comes out dashed.
- A rebuild in the open editor stands still for some minutes at "Land", while Unreal compiles the land material again for the old landscape.
- `kombat/roads.py` repeats numbers of `tools/pc/terrain.py`; `terrain.py` should write the lines of the roads into `map.json`.
- The three sunflower models stand on the same spots: 1200 plants per 100 square metres are 400 places.
- The mud on a vehicle is flat: `tools/models/from_files.py` gives it bumps, `kombat/vehicles.py` does not. The three `SM_turtle_*_walls.glb` come in with a warning about degenerate triangles.
- `pc/tests/check_python.py` fails in its stand-in for Unreal, which lacks `MaterialUsage.MATUSAGE_NANITE` and `log_error`; it failed the same way before the buildings and vehicles were added.

**Next for the PC:** the list in `docs/PC_NEXT.md`, in its order.

## Rules for the code

- Simple, readable, no dead code, no copies of the same logic, names that say what a thing is, comments only for reasons that are not obvious. Follow the style of the code around it.
- `KombatRules` is plain C++20 without Unreal headers and without exceptions. The same orders must always give the same battle, on every compiler. `RuleSet::Phone` must stay identical to the phone game: 0 differences in the replay test.
- `KombatWar` only shows and asks. Whether something is allowed, and what happens, is decided in `KombatRules` through `applyOrder` and its events.
- Every new rule has a test that would fail without it. See `pc/tests/README.md`.
- Never write "Overwatch": it is a sector of fire. Military designations, no makers' names. No real persons or units. Everything about real equipment has a source.
- The player never sees the dice, and never sees during a battle how bad a wound is.
- Commit messages: one clear line on what is different now.
