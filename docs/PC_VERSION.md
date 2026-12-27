# PC version: art direction

Reference: the look of Jagged Alliance 3 (screenshots from Nicholas, December 2026). It is a guide to mood and quality. Every model, texture and icon must be our own or licensed, and the setting is the war in Ukraine.

## Picture

- **Camera** low and close by default, about 45 degrees, with free zoom and turning. A soldier should fill a tenth of the screen height; the phone's high view stays as the far end of the zoom.
- **Light** an overcast grey day: nearly all light from the sky, soft shadows that fall beside things, colours held back. The warm, low evening sun with long shadows and haze is the second setting (`battlefield.LIGHTS`, and the Tools menu in Unreal). Later: dawn, snow.
- **Ground** blended textures with real grass, tyre and track marks, puddles, rubble, shell craters.
- **Cover is made of things**: wrecked cars, sheds, barrels, log piles, sandbags, concrete blocks, burnt-out vehicles. Each has a height and stops fire, as walls do in the rules today.
- **Ukrainian setting** sunflower and wheat fields, planted tree lines, village houses with tin roofs and painted fences, log-walled trenches, bus stops, power lines, autumn mud, anti-drone netting over roads, camouflage nets over positions.
- **Soldiers** full human models with animation for kneeling, leaning out of cover, prone, reloading, being hit. Enemies that are known but out of sight show as a pale outline.

## Panels

- Unit portraits with health and movement left, down the left edge.
- Weapon with ammunition at the lower left, actions along the bottom, "End turn" at the lower right.
- State over each enemy: healthy, wounded, no line of sight.
- Mouse and keyboard first, controller second.

## Maps

The five maps in `bf/core/maps.js` are the plan for the PC battlefields. `node tools/export-maps.js` writes each one to `build/maps/`: a JSON file with every shape, the heights of the land, and the kind of ground of each 5 m cell. Whatever the detailed version looks like, walls, cover and heights must stay where these files put them, because the rules read them.

| Map | Light and season | What the detailed version should show |
| --- | --- | --- |
| The river | High summer, clear | Reeds and mud at the banks, a stone road bridge, wooden side bridges, tiled roofs with shell damage |
| The village | Late summer, a grey overcast day; a golden evening is its second light | Sunflowers taller than a kneeling man, blue and green painted fences, carved window frames, fruit trees, a white church with golden domes, sandbag checkpoint |
| Tree lines | Late autumn, grey, low mist | Bare poplars, leaves on the ground, water in craters and wheel ruts, log-roofed dugouts, drone netting along the trench, rusted tank hulls |
| Factory town | Overcast, cold | Panel-built flats with glazed balconies, some floors open to the air, laundry, playground in the yard, tram and power wires, brick factory with broken skylights, containers |
| Slag heaps | Dry, warm low sun, dust | Bare black slopes with gullies, steel winding tower with turning wheels, conveyor bridges, coal wagons, miners' cottages |

Objects are listed in the export under `things` with their real size times 1.6, the scale of the vehicles in this version. If the PC version shows vehicles at true size, scale both back together.

## What carries over

`bf/core/` and `bf/data.js` hold every rule and number and contain no drawing code. The PC project is in `pc/`; start with `pc/README.md`. Its rules are a C++ translation of `bf/core/`. JavaScript stays the original: numbers, names and maps are carried over by `node tools/export-rules.js`, changed rules by hand, and `pc/tests` replays recorded phone battles to prove that both give the same results. The PC version replaces `bf/client/`, the models, effects and sound.

New for the rules: standing, kneeling and lying soldiers, and objects that can be destroyed.

## Bookmarked ideas

From Nicholas, 24 December 2026, for when work on the PC version starts:

1. **Units inside buildings.** With real 3D buildings, soldiers can go in and take positions: windows, upper floors, roofs, doorways.
2. **Destruction.** A tank that shoots a building blows a hole in the wall.

What the rules will need for this, to settle when the time comes:

- Buildings with floors, rooms and openings instead of one solid block. `buildings` in the map export already has size, turn and storeys for each.
- Places at windows and doors that a squad can take, with their own field of fire, cover and height. The squad shapes in `squads.js` pick places in the same way today.
- Walls in sections, each with strength. A shell's penetration and blast decide whether it makes a hole. A hole opens a line of sight, a way in, and takes away cover. Enough damage brings a floor or the whole building down on those inside.
- Holes and collapsed parts belong to the battle state, like shell craters now, so that saving, undo and replays keep working.
- A reason to clear a house: grenades through openings, close combat indoors, and weapons whose backblast makes them dangerous to fire from a room.

## Models made by script

Models that cannot be licensed are built in Blender by script, so every one can be rebuilt and changed.

- `python3 tools/models/build.py` makes everything in `pc/art`: textures, the 44 buildings of the village, and 37 smaller models.
- `python3 tools/models/scene.py <folder>` takes pictures of the finished files.
- `python3 tools/models/bake.py` makes `pc/art/vehicles`: T-72B3, BMP-2 and turtle tank in three looks each, as parts on joints with their masks. See `docs/PC_VEHICLES.md`. `vehicle_pictures.py` takes pictures of them.
- `python3 tests/models.py` checks them. All of them need `pip install bpy`.

**Rule: no building design is used twice.** The five maps hold 156 buildings: 92 houses, 6 barns and 58 others. The 44 of the village are done, each with its own design; the other four maps follow.

Still to do: walls that break during play (each side of a house is one surface now), better vehicles and poplars, furnished rooms. Nothing has been loaded into Unreal yet.

## Finished buildings

A building is finished when it has had its second pass: rooms, wear, growth, and what people have left there. Eleven are done. `finished.py` holds `khata`, `ruin` and `school` (new, for the first morning), `crossroads.py` the eight houses a player sees first. `mapIndex` in `index.json` says which plain house of the village each one replaces; `school` has none, because it belongs to the town of the first morning.

- `layers.py` holds storeys, rooms and levels of detail, `wear.py` the second pass, `furniture.py` what stands inside.
- `rooms.py` divides a wing into rooms, joins them with doors, and furnishes them by use and by what has happened since: `lived`, `left`, `looted`, `held` by soldiers, or `burnt`. Walls step aside for windows, and every room can be reached. New houses should use it instead of placing every chair.
- `python3 tools/models/yard.py <folder>` takes the pictures. `WIDTH=900 SAMPLES=16` in front of it gives quick ones.
- `wear.second_pass(house, Past(damp, cracks, growth, mended, litter), vines)` works on any building drawn as `Layers`. All chance comes from the seed of the building.

Each building is several files in `pc/art/models/finished`, listed in `index.json` under `finished`:

| File | What |
| --- | --- |
| `storey0`, `storey1`, `roof` | Seen from near by. Hide the roof and the upper storeys to look in |
| `..._marks` | Dirt, cracks and window glass of that layer. See-through, so without Nanite |
| `far1`, `far2` | The whole building from about 60 m and 150 m, for a computer without Nanite. Unreal does not need them |
| `<name>_plan.json` | The floor plan for the rules |

### Placing one in Unreal

None of this is in `Content/Python` or the game yet. It has been checked against those scripts and the headers of 5.9, and never been seen running. Do 1 to 4 for place 0 first, look at it, then take all.

1. **Import** (`models.py`, `import_all`). From every entry of `index['finished']` that has a `mapIndex`, take the files of `layers` except `far1` and `far2`: Nanite thins the others by itself. That takes two calls of `import_files`, because one call has one set of options: the files ending in `_marks` with `build_nanite` off, since they are see-through, the others with it on. In both, `pipeline.common_meshes_properties` needs `recompute_normals = False`, or vines and weeds are lit like walls. Then `finish` as for every model.
2. **Light.** A storey is one mesh with all its rooms, and Lumen covers a mesh with 12 cards unless told otherwise, too few for the inside. Set `max_lumen_mesh_cards` to 64 on every `storeyN`, the way `keep_own_normals` sets its value. If rooms stay black or blotchy, this is the first place to look.
3. **Materials** (`materials.py`). Two things:
   - Slots with `"blend": true` (`Stains`, `Pane`) get a third parent, `M_Film`. It is `M_Surface`, two-sided, with `blend_mode` `BLEND_TRANSLUCENT`, `translucency_lighting_mode` `TLM_SURFACE`, no Nanite usage, and the red channel of `opacity` into `MP_OPACITY`. `build_instance` skips the opacity picture of everything that is not `cutOut`: let `blend` through as well. Until then the slots become `M_Surface` and the walls look boarded up with brown sheets.
   - `LeavesVine`, `LeavesDull`, `Weeds` and `GrassesDull` need the switch `SameNormalOnBothSides`, without the other numbers of `GRASS`. Otherwise every second leaf is dark.
4. **Place** (`battlefield.py`, `place_buildings`). Write an actor `ABuilding` next to `AScatter`, with `Fill(const TMap<FString, UStaticMesh*>& Layers)`: one static mesh component for each layer, all attached to the root without any offset. Add each one with `AddInstanceComponent` before `RegisterComponent`, or it is gone when the level is loaded again. Where `mapIndex` is the number of the building, spawn it at `at(spot)`, `turned(spot['turn'])` instead of the plain model, and add nothing to the turn: the files already face their street.
5. **Collision.** `storeyN` and `roof` block with their own shape, which `finish` sees to. `_marks` get `NoCollision` and `LDMaxDrawDistance` 8000. Unreal uses a coarser copy of a Nanite mesh for this: good enough for the mouse. What can be seen and hit is decided by the rules from the floor plan, never by a line through these meshes.
6. **Looking in.** `ABuilding::LookInto(Level)`: if one of the player's people is inside on level `n`, `roof` and every `storeyK` with `K > n` go, each with its `_marks`. With people on several levels the one who is selected counts. To go means `SetVisibility(false)` and `NoCollision`, so that the mouse reaches the floor. `Hidden Shadow` stays off, so that daylight falls into the open room. Who is inside follows from `outline` and `level` of the `rooms` in the plan.

What to look for the first time: the front door faces the street, no wall of the plain model shines through, dirt lies thinly on the walls, the panes let the room show, and with the roof gone every room has light, a floor and its walls.

A flat roof that people can stand on is a room of its own in the plan, on the level of the storey that leads out to it, and its model belongs to that storey. `tests/models.py` checks that nothing of a storey stands up above its walls once the layers over it are gone.

### The floor plan

The plan uses the frame of the model file: metres, x right, z towards the front, turns clockwise from above, like the boxes and wall posts of the map.

- `rooms`: name, level, height of the floor, height of the room, outline.
- `walls`: from, to, thickness, material, level, whether outside, `openings` (door or window, state, place along the wall, width, sill, height) and `sections` of about two metres, each `whole`, `holed` or `low`. A section is what a tank round takes out.
- `posts`: where to stand at a window, and which way it looks. The same as a wall post of the map, with a level and the opening it belongs to.
- `cover`: boxes for stoves, sandbags, cupboards and the like, with height and material.
- `stairs`: the level they start on, their width, and `way`, the points one walks from the foot to the floor above.

The state of a window is `whole`, `shot`, `burnt`, `shut` (shutters closed, somebody inside can open them) or `boarded`. Only boarded ones have no post.

### What buildings cost

- **Pictures** are shared. All buildings together, plain and finished, need about 150 MB of graphics memory, however many are added, as long as they use the slots of `materials.json`. A new texture set costs 1 to 10 MB, once.
- **Files** cost about 2 to 3 MB for each finished building. Normals are stored in bytes (`KHR_mesh_quantization`), and the two far models leave out every surface that is too narrow to be seen from there.
- `tests/models.py` holds the limits.

The rules still need: the strength of each material, sight and fire through openings, and a map place that points to a plan instead of a solid block. The models still need walls that can lose one section: each storey is one mesh today.
