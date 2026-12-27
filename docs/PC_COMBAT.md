# Combat in the PC version

What the PC version adds to the phone game's rules. Agreed with Nicholas on 26 December 2026. A battle has a `RuleSet`: with `Phone` none of this exists, and recorded phone battles must still give the same result to the last digit.

| What | Where in `pc/KombatWar/Source/KombatRules` |
| --- | --- |
| Fire in the enemy's turn | `Reactions.h`, `Reactions.cpp` |
| What armour stops | `Protection.cpp` |
| What a hit does to a vehicle | `Damage.cpp`, `Faults.h` |
| Wounds, seats, panic | `Crews.h`, `Crews.cpp` |
| How rank changes all of it | `Ranks.cpp` |
| What the computer does | `Tactics.cpp`, `Commanding.h` |

## Fire in the enemy's turn

Crossing in front of an enemy costs something. Passing him while he cannot fire does not.

- **Snap shot.** A unit that sees an enemy move across its front fires once before its own next turn, up to 250 m and badly aimed. It does not look behind itself. Drone pilots and missile teams never do it, and `order::HoldFire` stops any unit from giving itself away.
- **Sector of fire** (`order::Sector`). Takes the weapon's action. Aimed shots at whatever moves through 46 degrees, to the full range of the weapon. One shot for a big gun, two for the rest. It ends when the unit moves or its next turn begins.
- **Final protective line.** The same for machine guns only: a lane of 8 degrees to 300 m, and up to four bursts.
- **Loading.** A tank or howitzer that has fired its main gun cannot react with it until its next turn. The machine gun still can, so vehicles may pass and soldiers may not. Elite crews have loaded again in time.
- **Rank.** Conscripts fire a snap shot only after an enemy has moved 40 m in their view, and seldom hit. Elite crews fire at once.
- Nobody fires a warhead when a friend stands too close to the target. Drones in the air are not fired at in this way.

`alertOf()` and `whoCovers()` tell a view what to mark.

## Armour does what it was built to do

Bullets are compared with the biggest one that each side of a vehicle is rated to stop. A rated bullet never comes through, no matter how many are fired, and does no damage at all.

| Vehicle | Front stops | Sides and rear stop |
| --- | --- | --- |
| T-64BV, T-90M, Bradley, Gepard | 12.7 mm | 12.7 mm |
| BTR-82A, BMD-4 | 12.7 mm | 7.62 mm |
| Msta | 7.62 mm | 7.62 mm |
| MT-LB | 7.62 mm | 5.45 mm |
| Bohdana | 5.45 mm | 5.45 mm |

- One size too big gets through 70% of the time up to 80 m, falling to never at 350 m. So a 12.7 mm gun beats the side of a BTR from close by, and a 7.62 mm machine gun the side of an MT-LB. Extra bricks stop that.
- Autocannon, shells and missiles are weighed against the thickness, as in the phone game. What fails by a wide margin does nothing.
- Hand grenades do nothing to a vehicle. Splinters of a big shell close by come through thin sides.

Sources, looked up on 26 December 2026:

- BTR-82A: hull sides about 9 mm, front thicker when the slope is counted ([Wikipedia](https://www.wikipedia.org/wiki/2S23), marked there as uncited); 12.7 mm at the front and 7.62 mm all round ([vehicle summary](https://forum.warthunder.com/t/btr-82a-cornerstone-of-the-russian-army/9028)); the maker only promises small arms and splinters ([Rosoboronexport](https://roe.ru/en/production/land-forces/armored-combat-vehicles/bronetransporter-btr-82a/)).
- MT-LB: 7 mm at the sides and rear, 7 to 14 mm at the front, and 7.62 mm can get through ([Militarnyi](https://militarnyi.com/en/articles/mt-lb-combat-chariot-of-the-russo-ukrainian-war)).
- 12.7 x 108 mm B-32: 22 mm of armour at 100 m ([data sheet](https://www.scribd.com/document/713121843/Cal-12-7x108mm)).
- The other rows are from general knowledge and have not been checked against a source yet.

## What a hit does to a vehicle

Hull points are only one part of it. No single hit could destroy a T-90 before this, wherever it struck.

**A hit that gets through** may set off the ammunition. The turret flies, 85% of the people inside die, and the vehicle is gone. Chance for a shell, rocket or missile:

| Hit from | T-90M | T-64BV | Bradley | BTR-82A |
| --- | --- | --- | --- | --- |
| Side | 40% | 28% | 15% | 55% |
| Rear | 28% | 20% | 11% | 51% |
| Top | 32% | 22% | 12% | 52% |

- A drone's warhead has 70% of that chance, one round of a burst 30%, a bullet 5%. Cages and screens lower it.
- Thin armour makes it worse for a big warhead: it tears the vehicle apart. A dart goes straight through a light vehicle and does less.
- If the ammunition holds, the hit costs hull points and may break the engine (65% from behind, for an engine at the back), break the gun, or strike somebody.

**A hit that does not get through** can still matter. Each round of a burst smashes the sights 12% of the time, a big shell 30%. A big shell breaks a track 12% of the time. Rifles do nothing.

| Broken | Effect until the battle is over |
| --- | --- |
| Drive | Cannot move. Poor crews may run. If the battle is lost, so is the vehicle, but the crew walks home. |
| Sights | Sees 40% less and hits less than half as often |
| Gun | Only machine guns are left. A Bradley keeps its missiles. |

**Reactive armour goes off once.** After a shell or missile hits the front or side of a T-90 or T-64, there is a 40% chance that the next one finds that side bare.

**Two belts.** The BTR, Bradley and Gepard choose between armour-piercing and high-explosive. Armour-piercing does at least half as much again to every light vehicle, and bursts that get into one shred it. A Gepard has 20 armour-piercing rounds for each gun, which is one burst.

Sources, looked up on 26 December 2026. The percentages above are ours, set to fit these:

- The shells of a T-72, T-80 or T-90 lie in a ring under the turret, with no wall between them and the crew. A hit through the side or roof can set them off ([RUSI](https://rusi.org/explore-our-research/publications/commentary/technical-reflections-russias-armoured-fighting-vehicles)). RUSI also notes T-72s that took several rockets and did not blow up.
- Spare shells outside the ring cause much of it, and the T-90M keeps some of those outside the hull ([Wikipedia](https://en.wikipedia.org/wiki/Jack-in-the-box_effect)).
- A count of damaged and destroyed tanks up to January 2023 found exploded ammunition in 14 of 44 T-64s, about 60% of T-72s and 62.5% of T-90As ([private study on X](https://threadreaderapp.com/thread/1620512558326374400.html)). Those are lost tanks, not hits, so the chance for one hit must be lower.
- PG-7VL goes through more than 500 mm of steel, PG-7VR through about 600 mm behind reactive armour ([RPG-7](https://en.wikipedia.org/wiki/RPG-7)).
- In January 2024 a Bradley's 25 mm gun probably smashed the sights of a T-90M. The crew left it and a drone finished it ([TWZ](https://www.twz.com/armor-experts-breakdown-video-of-ukrainian-m2-bradley-mauling-russian-t-90m-tank)).

## People inside

- A hit that comes through may strike one of the crew, if the vehicle has not blown up: 25 to 30% for bullets, bursts and darts through thin armour, 60% for shells and missiles. From the side, rear or top it may be somebody of the squad riding inside instead.
- A wound is light, serious or deadly. Two light ones make a serious one. Wounds heal after the battle. The dead stay dead, and a new crewman costs a point.
- **Driver:** the vehicle is as fast as ever but stops short, rolls past or drifts off, by up to 35% of the way or 45 m at worst (`strayOf()`).
- **Gunner:** loses up to half of his aim. **Commander:** the vehicle sees up to 30% less and reacts later. **Loader:** without one a howitzer fires every other turn.
- Nobody at the wheel or the gun means no driving or no firing. `order::Swap` puts somebody else there. It takes the whole turn, and he is not as good at it.
- **Rank decides how much it matters.** The same graze costs an elite driver a fifth of what it costs a conscript. After a serious hit half of all conscript crews and a quarter of reservist crews abandon the vehicle.

## Single soldiers

A soldier is a unit of his own (`Soldiers.cpp`). The numbers are at the top of that file.

- **Posture.** Standing, crouching or lying down. Crouching makes him a fifth harder to hit and 30% slower. Lying down makes him almost half as easy to hit and hard to find, but he crawls at a third of his pace.
- **Pressure**, 0 to 100. Every round that passes close adds to it, and so do hits, blasts and a friend going down. It takes away up to 55% of his aim and 70% of his pace. From 80 he is pinned. It fades every turn, and a high rank softens it.
- **Wounds.** A hit is a hidden roll: light, serious, crippling or dead. The weapon sets the odds. A rifle bullet wounds lightly in about half of all cases and kills in about one of eight. The view must not show how bad it is before the battle is over.
- **Splinters.** Crouching keeps off 15% of them and lying down 30%. A 30 mm high-explosive shell of the BTR-82A covers about 110 square metres of standing people, and 70 to 80 of people who lie down ([data collected here](https://thesovietarmourblog.blogspot.com/p/30x165mm-cartridges.html)). Ours come to about 90 and 73.
- **Casualties.** Whoever is down bleeds for three or four rounds. A medic stops that at once, anybody else in half of all tries. He can also be carried off: 30 m from the edge of the battlefield he is safe.
- **Action points.** Everything a soldier does is paid from one pool (`ActionPoints.cpp`), full again at the start of his turn. Rank sets its size: 8 for a conscript, 14 for the best. A whole walk costs 8 points, so the ground covered by one point depends on his pace.
- **Ways to fire.** A burst costs what the weapon says. A snap shot costs 3: half the rounds, three quarters of the aim. An aimed shot costs 7: one round, twice the aim, and cover counts half. Weapons that fire one large round have only one way.
- **Sector of fire.** Watching a sector takes all the points that are left. The more there were, the more often he fires.
- **Collection points.** The leader's point lies in the rear from the start and cannot be lost. A medic can set up another one anywhere, a leader too if no medic is left (`CollectionPoints.cpp`). A casualty who is brought within 8 m of a point leaves the battle alive. A forward point is lost when an enemy comes within 15 m and none of its own side stands there.
- **Allies.** Units with `isAllied` belong to the player's side, but `Commander(Whose::Allies)` moves them. The player can only call to them (`order::Call`).

`TestBattle.cpp` puts all of this into four small missions, and `pc/test-battle` makes them playable in a browser.

| Mission | What happens |
| --- | --- |
| `Hold` | Waves attack a village. From round 9 the player may go, or stay and beat everybody. The waves are all there are, and the last few give up. |
| `Assault` | House by house from the west end, with the tank beside the group. The defenders are dug in from the start and fall back once seven in ten are lost. A BTR-82A comes in round 4. |
| `Raid` | An unmanned howitzer stands behind a house. Destroy it with a rocket or a drone, or by ending a round beside it with no enemy near, and get out before help comes: along the near edge of the map, or the near part of either side (`Leaving.h`). |
| `FirstContact` | Four people, on the first morning, against a reconnaissance vehicle and three men on foot. |

**Leaving.** No order ends a battle at once. When a raid is done, or a plan allows it (`Plan::leaveFrom`), whoever ends a round at a way out is gone, with the casualty he carries. The battle is over when nobody is left on the field. Anybody who was not carried out is missing.

## The enemy

The computer runs the enemy and the player's allies by the same code (`Commander.h`). It gives the same orders as a player, sees only what its side sees, and remembers for three rounds where somebody was and whether he fired. It never rolls the dice in advance. One thing is left from the phone game: a drone that hunts howitzers knows roughly where one has fired.

A plan sorts units into bands (`Bands.h`), and each band has a way to fight. Once a round `Tactics.cpp` tells everybody in it what to do. The numbers are at the top of that file and are ours. The other files choose the single moves and shots; `Commanding.h` lists them.

| Way | What they do | Seen in the war |
| --- | --- | --- |
| `Defend` | Each watches ground that nobody else does. They open fire at 150 m, unless they are under fire already. Conscripts fall back after losing 30%, veterans after 70%, and a machine gun leaves last. Seasoned soldiers throw the enemy out of a position that he has just taken. | [1], [2] |
| `Probe` | Badly trained men go straight on, three at a time. Their task is to find out who shoots. | [1], [3] |
| `Assault` | Can wait behind a probe until two of the player's people have fired, or for four rounds. Then the machine guns hold heads down while the others move behind smoke and throw grenades. When one half is 50 m ahead, they change over. Without their leader they fight one by one. | [1], [3] |
| `Infiltrate` | Slowly, bent low, from cover to cover and out of sight. They do not fire. When most of them have gathered at their meeting place, they attack from there. | [3], [4] |
| `Column` | Down the road at walking pace, vehicle first, as if nobody were there. An ambush costs them a round before they fire back over any distance, and then they attack. | [5] |
| `Withdraw` | Machine guns fire, others throw smoke, and all of them go. | |

- Nobody is ready for his first enemy. In the round in which guards first see somebody they fire only within 60 m, and so does a vehicle in the round in which it arrives.
- A vehicle that has moved in this round does not fire its big gun at people. Whoever sees it drive up has a turn to do something about it.
- Allies hold where they are until the player calls them.
- Rank changes behaviour, not only aim. Conscripts and reservists never take aimed shots. Seasoned soldiers first hit whoever they have seen firing, the more often the sooner.
- If the player's people draw back, seasoned soldiers go after them. The others take the ground and stay there.
- Rounds of a Russian smoke grenade: the RDG-2 smokes for 60 to 90 seconds and lays a screen up to 30 m long ([RDG-2](https://en.wikipedia.org/wiki/RDG-2)).

Sources, looked up on 26 December 2026:

1. RUSI, Meatgrinder, May 2023 ([report](https://rusi.org/explore-our-research/publications/special-resources/meatgrinder-russian-tactics-second-year-its-invasion-ukraine), read in [a copy of its text](https://0x21-c2.pen0.pages.dev/hkers/2023-05-19-meatgrinder.html)): teams of two to five go first and show where the defenders are; better troops follow and throw grenades before they enter a position; lost positions are sometimes retaken by quick counterattacks. It does not mention smoke; source 3 does, as a means to deceive.
2. The share of losses at which each rank gives way, and the 150 m, are ours. No source gives numbers.
3. [Jamestown](https://jamestown.org/lessons-learned-from-russias-war-against-ukraine-russian-military-adaptation-and-defense-implications-for-baltic-states/): four to eight men, moving in pairs, in waves of which the first is there to draw fire; heavier weapons come later; ditches and thermal capes hide them on the way.
4. [Euromaidan Press, January 2026](https://euromaidanpress.com/2026/01/28/russian-forces-intensify-infiltration-attempts-on-pokrovsk-front-ukrainian-officer-says-maps/): small groups avoid contact, collect behind the line, and then go for drone crews and supporting weapons.
5. [Canadian Army Journal](https://www.canada.ca/en/army/services/canadian-army-journal/articles/2025/21-2-geroux-russian-urban-operations-doctrine.html): in February 2022 light vehicles drove into Kharkiv with soldiers walking beside or behind them, and a column in Bucha was ambushed on its way through.

`kombat-missions` plays each mission computer against computer many times, see `pc/tests/README.md`.
