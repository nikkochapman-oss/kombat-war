# Vehicles in Unreal

`pc/art/vehicles` holds everything; `vehicles.json` says how it goes together. Three vehicles, three looks each: `t72b3_`, `bmp2_`, `turtle_`. `tools/models/bake.py` makes the folder, and `tools/models/from_files.py` is this recipe as working code in Blender. `python3 tools/models/vehicle_pictures.py NAME close --files` shows how it should look.

**Import** each `.glb` as the village models, with Nanite, plus: keep vertex colours, full precision UVs, own normals. Masks are linear, not sRGB (`TC_MASKS`). There are no levels of detail, because Nanite makes them.

**Put together** `looks.NAME.joints`: every joint has a `part`, a `parent`, `at` and `turn`. In Unreal: location `(at.x, at.z, at.y) * 100`, rotation `Quat(-turn.x, -turn.z, -turn.y, turn.w)`, relative to the parent. A vehicle looks along +Y. One wheel file sits on twelve joints.

**Turn** a joint in its own axes, after its placement:
- `turret`, `cupola`, `launcher` about Z, plus is to the right. `gun` and `roof_gun` about X, plus is up. Hatches about X, plus opens (the driver's hatch of the T-72 swings about Z). `door_left` about Z plus, `door_right` minus. `roof_hatch_left` about Y plus, `roof_hatch_right` minus.
- `wheel_`, `idler_`, `sprocket_` about Z: to drive forward, minus on the left and plus on the right, metres driven / .42 (BMP-2 .35) in radians. Each track is one stiff piece and stays still.

**Material**: one parent for `VehiclePaint`, `VehicleSteel` and `VehicleCloth` (two-sided, masked). `WoodDark` is the village's. UV0 is for tiling sets, UV1 for masks. `V` is the vertex colour: Unreal keeps it in sRGB, so raise RGB to 2.2 (a clean T-72 must be `#3d4833`), but not alpha. For each look and for `body` or `gear` one instance. `about` has the constants.
1. `Fine` = brightness of the tiling set in `about.fine` / its average, at half strength. `C = V.rgb * Fine`. Roughness: paint `V.a`, steel `.65 - .15 V.a`, cloth `.92`. Metal: `V.a` on steel, else 0.
2. Only with `camouflage` (grey `K`), on paint: `C *= lerp(pale, 1, 2K)`, then `C *= lerp(1, black, 2K - 1)`, both clamped, from `camouflageSteps`.
3. `edges` (grey `E`): to `.30` paler (`C * 1.3`), `.30` to `.70` to `primer`, `.70` to 1 to `bareSteel` with metal `.8`.
4. `mask` blue: lerp to `stainColour * Fine`. Green: lerp to `dustColour` by `saturate(G * 2.4 * dust) * .8`.
5. Red is mud. `level = (1 - R) * 4` metres; `Mud = smoothstep(mudHeight + .30, mudHeight - .15, level)`. Lerp to `mudColour * brightness of DirtRoad / its average * (1 - .5 mudWet)`, roughness to `.95 - .65 mudWet`, metal to 0.
6. Cloth: `V.a` is 0 on nets. Opacity = `T_Netting + V.a > .3`, tile .8 m; where the picture is above .6 the strip is pale (`C * (1.9, 1.35, 1.35)`).

**For each battle** set `mudHeight` (0 dry summer, .3 road, .7 field, 1.1 autumn), `mudWet` (0 to 1) and `dust` (0 after rain, .6 dry). The values in the file are those of the pictures.
