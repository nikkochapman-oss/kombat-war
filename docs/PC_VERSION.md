# PC version: art direction

Reference: the look of Jagged Alliance 3 (screenshots from Nicholas, December 2026). It is a guide to mood and quality. Every model, texture and icon must be our own or licensed, and the setting is the war in Ukraine.

## Picture

- **Camera** low and close by default, about 45 degrees, with free zoom and turning. A soldier should fill a tenth of the screen height; the phone's high view stays as the far end of the zoom.
- **Light** one warm, low sun, long soft shadows, haze in the distance, dust in the air. Later: overcast, dawn, snow.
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
| The village | Late summer, golden evening | Sunflowers taller than a kneeling man, blue and green painted fences, carved window frames, fruit trees, a white church with golden domes, sandbag checkpoint |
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

- `tools/models/buildings.py`: the building kit. Six types so far: farmhouse, brick house, timber house, shop, barn, burnt house. A type and a seed always give the same building. Walls are 2 m sections, so any one can be swapped for its breached version.
- `tools/models/church.py`: the church on the village map, 10 by 18.5 m as on the map. White walls, two gilded domes, a bell tower with a ladder and three bells, an icon screen inside. `hit` is the same church after two shells, through the nave wall and the dome.
- `tools/models/street.py`: builds a street and takes a picture of it.
- `tests/models.py`: checks the kit. All of them need `pip install bpy`.

**Rule: no building design is used twice.** The five maps hold 156 buildings: 92 houses, 6 barns and 58 others. `different()` gives look-alikes another seed. Landmarks (schools, apartment blocks, factory halls, silos, towers) are not in the kit yet and get their own designs.

Still to do: colours, rust and wear exist only inside Blender and must be baked to image files before the export carries them. Nothing has been loaded into Unreal yet.
