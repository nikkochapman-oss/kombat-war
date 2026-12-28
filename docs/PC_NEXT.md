# What the Claude on the owner's PC does next

Written by the cloud side, in this order. Push after every step and strike it out here. After every step play it yourself as far as you can, look at pictures from the running game and read the log. Then tell the owner in a few plain sentences what he can try now and how to start it.

1. ~~**Buildings.** The ten finished buildings have replaced the plain models at their places, so until this step is done a rebuild shows grey boxes there. Place them as `docs/PC_VERSION.md` says under "Placing one in Unreal", import one file first and look at it. Roof and upper floors have to be separate parts, because they disappear when one of the player's people is inside (step 3).~~ Done on 27 December 2026.
2. ~~**Frame rate.** The village fell from 80 to 98 frames a second to 55 to 65 since the plants are drawn up to 350 m. Get it back above 80 in the same small window without bare ground at the far zoom: for example fewer plants with distance, ground colour for the far part, no plant shadows and wind far away, and the 1200 sunflowers that stand on 400 spots. Measure before and after at three zoom levels.~~ Done on 27 December 2026: 93 to 110 frames a second at 12 m, 45 m and 220 m, where it was 64 to 78. The land is cut into a quarter as many pieces, which is all it took; plants, shadows, wind and sunflowers are as they were.
3. **The test battle in the village**, first the mission Assault from `Kombat/TestBattle.h`, then Hold, Raid and FirstContact. `pc/test-battle` is the same battle in the browser: take from it what the player can see and do, not its looks. What is allowed and what happens comes from `KombatRules` through `applyOrder` and its events. `KombatWar` only shows and asks.
   - Everybody stands on the real map, with the camera on the player's group and turned towards the enemy. Simple figures will do as long as standing, kneeling and lying, friend and foe can be told apart. Use the vehicles of `docs/PC_VEHICLES.md` where the battle has one of them, and plain stand-ins for the rest.
   - Choose somebody, see where he can go and what it costs, move him in metres without a grid, end the turn.
   - Show only what the player's side sees.
   - Shoot, throw, treat, dig in, reload, hand over, change posture, sector of fire, calls to the allies. The same words about a chance as in the browser: no dice, and never how bad a wound is.
   - Play the events one after another so that the player can follow what happened, with a way to speed it up or skip.
   - A panel for the chosen person, the round, the news, and the end of the battle. The owner wants each kind of choice to look different, so build it after `docs/PC_PANEL.md`. The drawings are in `pc/test-battle/pictures.js`.
   - State on 27 December 2026: all of the above runs in Unreal and was played in all four missions, with two exceptions. The panel is still one row of plain buttons, not yet after `docs/PC_PANEL.md`. And what the rules gained on that day is not in it yet: calling for fire, the jammer, choosing the loadout, and the reminder that the allies wait. Both come next. `CLAUDE.md` says how it is built and what was not played.
4. ~~**Vehicle material**, as `docs/PC_VEHICLES.md` describes it.~~ Done on 27 December 2026: `kombat/vehicles.py` and `AVehicle`; every look stands in the level `Vehicles`. Three things differ from what the document said and are corrected there: the vertex colour arrives in linear light, so it is not raised to 2.2; worn edges, dulling by dust and stains, and the pale strips of nets are as `tools/models/paint.py` and `from_files.py` have them.

5. **What the first soldier needs from Unreal.** His body, uniform and gear are made on the cloud's side and follow as models.
   - The skeleton: write the rest pose of Unreal's standard mannequin (UE5 Manny) into `tools/models/mannequin.json`, read out of the engine by a small script in `Content/Python`: for every bone its name, its parent, and its position and turn relative to the parent.
   - The head: find out what MetaHuman needs on this PC and whether its head can sit on a body of our own with that skeleton. Say what the owner has to click himself, in plain words, and make one head only: a tired man of about 30 with stubble and short hair. No real person's face.

6. **What the rules have gained since the battle runs in Unreal** (28 December). The browser's battle shows most of it, so take the wording and the way of showing from there.
   - `TestMission::Drones`, the fifth mission: put it into the list of missions. Whoever flies a drone is tagged "Flies a drone", what is heard of a drone shows its direction, and the top line says when too few are left to hold the square.
   - A called tank acts in the same round, and the enemy uses the time when the player waits in the assault.
   - `event::Dead::wasSeen` and `event::Shot::fromSector`, see `CLAUDE.md`.
   - Weather, prisoners, parked vehicles and friendships are in the rules, but no mission uses them and the browser has no buttons for them yet. Wait with those.

Not now: more soldiers, animations, sound. If the rules lack something, make the small addition in `KombatRules` with a test and say so in the commit message. The rules are still being worked on, so keep such additions small and pull often.
