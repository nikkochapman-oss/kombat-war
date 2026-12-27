# The campaign of the PC version

**On its way out.** The campaign on the district map, `PC_CAMPAIGN_MAP.md`, replaces these eight battles as soon as the battle speaks its language (`Kombat/District/BattleContract.h`). Until then this one stays playable.

A small army that gets better against a large one that does not. Nicholas, 26 December 2026: it is not meant to be balanced like a single battle.

All of this is in `pc/KombatWar/Source/KombatRules`. The phone game keeps its own, older campaign.

| What | Where |
| --- | --- |
| The eight battles, and who comes when | `Private/Missions.cpp` |
| The five commanders | `Private/Profiles.cpp` |
| Ranks | `Private/Ranks.cpp` |
| Parts for vehicles | `Private/Upgrades.cpp` |
| Points, experience, start army | top of `Private/Campaign.cpp` |

## The two sides

- **The player** starts with six units and one more from the commander, and has room for 12. Crews that live gain experience and rise from Regulars to Elite, who hit 40% more often and are hit 25% less. Destroyed vehicles are gone for good.
- **The enemy** grows from 6 units to 26 and arrives in waves. Most are Conscripts or Reservists, who hit less and are hit more. Conscripts and reservists on foot give up when half of a squad is down. Seasoned crews are rare and guard what matters.

A battle cannot be won by wiping out the enemy while a wave is still on its way. The panel must announce waves early enough to act on it.

## Commanders

Chosen before the first battle. Each brings one unit and one bonus, and two more bonuses after 2 and 5 battles won.

| Commander | Brings | From the start | After 2 | After 5 |
| --- | --- | --- | --- | --- |
| Maneuver specialist | Bradley | Vehicles drive 15% further and are 10% harder to hit | New vehicles 25% cheaper | Vehicles 20% harder to hit |
| Drone dominance | FPV team | One more drone per team | Drone teams and new drones 15% cheaper | Drones fly and see 10% further |
| Fire support | Bohdana | One more round of each kind for howitzers | Drones see 10% further | Another round of each kind |
| Assault infantry | Stugna-P | Soldiers 20% harder to hit | Squads and missile teams 40% cheaper, new soldiers too | Soldiers walk 20% further and hit 15% more |
| Logistics | Stugna-P | Repairs, drones and parts 35% cheaper | Room for two more units | All new units 15% cheaper |

## Parts for vehicles

Bought between battles and lost with the vehicle.

| Part | Points | From battle | Good for | Costs |
| --- | --- | --- | --- | --- |
| Netting | 2 | 1 | Harder to see until it moves or fires | |
| Side screens | 2 | 2 | Shaped charges from the side | |
| Reactive bricks | 4 | 3 | Stronger front and sides | |
| Cage | 3 | 3 | Diving drones | Some sight |
| Jammer | 4 | 4 | Radio drones nearby, also our own | |

## How hard it is

`kombat-campaigns` lets the computer play whole campaigns with each commander. It throws units away more freely than a person, so read its numbers as a comparison and not as the player's chances. On 26 December 2026, with the combat rules of `docs/PC_COMBAT.md` and 40 campaigns each:

| Battle | Enemies | Computer wins |
| --- | --- | --- |
| First contact | 6 | 100% |
| The west bridge | 10 | 98% |
| Trench line | 13 | 96% |
| The village | 19 | 99% |
| The main bridge | 19 | 86% |
| Slag heaps | 21 | 86% |
| Counterattack | 26 | 51% |
| Headquarters | 23 | 41% |

Whole campaigns won: Fire support 21 of 40, Drone dominance 17, Logistics 13, Assault infantry 10, Maneuver 9. A commander below 7 is a dud, one above 24 makes the others pointless.

This row of eight battles will be replaced by operations that the player chooses, so it is not tuned any further.

## Next

- Three FPV drones as a choice for each team: home-made (cheap, unreliable), radio (fast, can be jammed), fiber (cannot be jammed, slower, dearer).
- The parts above as separate models that can be bolted onto every vehicle.
