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
| Weather, prisoners, parked vehicles, pairs | `Weather.h`, `Prisoners.h`, `ParkedVehicles.h`, `Pairs.h` |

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

## Drones and guided shells

- **Numbers of our own.** Where the phone game is wrong about a weapon, the PC version has its own number in `tools/pc/corrections.js`. `kindOf(kind, rules)` returns the one or the other.
- **Two steps.** A diving drone first has to arrive (`arrivalOf()`, `Steering.cpp`) and then to hit. RUSI counts 60 to 80 of 100 that never reach their target. Ours: with nothing in the way 70% of radio drones arrive and 80% of those on a fibre, more with a good pilot. Each machine gun and each anti-air gun near the target takes some of that away. A jammer leaves radio drones 35%. Trees tear a fibre: up to 60% are lost in deep wood.
- **Fibre or radio.** A drone on a fibre flies two thirds as far as one with a radio in a turn, and no jammer stops it.
- **Cameras.** Each drone has a value for its picture: .2 for the cheap camera of an attack drone, .7 for a small quadcopter with zoom, 1 for a fixed wing. It decides from how far off the drone finds a soldier (`shownWithin()`, `Cameras.cpp`): 190, 370 or 480 m for somebody who walks in the open. Keeping still leaves 55% of that, lying down 75%, a trench or the wall of a house 60%, trees 30%, and into a dugout nothing sees further than 25 m. Whoever has fired is seen as if he stood in the open.
- **Shotgun.** Anybody can take one along. In his own turn he can fire at a drone up to 50 m away. In the enemy's turn he fires at one that dives on somebody within 25 m of him, for two shells, and a regular brings down three of ten (`AntiDrone.cpp`). Against people it is of use only up close.
- **Portable jammer.** `order::Jam` switches it for a point. For 70 m round it only 35% of the radio drones still arrive, and one that hovers there falls in half of all cases. It does the same to the own ones, and nobody in there hears his leader over the radio. It weighs 15 kg.
- **Hearing them.** `Listening.h`, the distances are ours. An ordinary soldier hears an attack drone within 200 m and a quiet one within 90, unless he is pinned. `heardBy()` gives the direction to an eighth of a turn, and whether it is close.
- **Finding the pilot.** Whoever hears a drone take off knows the direction to within 15 degrees to either side (`Battle::bearings`). Two such wedges from different places cross where he sits. A drone on a fibre leaves its thread on the ground (`Battle::threads`): soldiers find it within 20 m, a good camera within 60, and it leads to him.
- **Whose drones.** `Kit::drones` gives somebody other drones than his kind usually has, or some to a man who is no pilot. He flies two ranks below his own. `quad` finds people and carries nothing. `uaRadioFpv` is faster than a drone on a fibre and can be jammed.
- **Guided shells.** Excalibur needs satellites. `Plan::satelliteTrust` says how far they can be trusted: about .06 from August 2023 on (Carnegie). Krasnopol needs somebody who holds a laser on the target: eyes on the ground or a drone with a good camera. Without its guide such a shell lands up to 28 m off.
- **Backblast.** An M72 or an RPG-7 fired out of a dugout burns everybody in it. The NLAW is made for closed places.

## Called fire

`order::CallFire` (`Fires.h`, the numbers in `tools/pc/fires.js`). Two people decide how well it falls.

- **The observer** is whoever sees the place. A regular's first rounds are 40 m off on average, and each correction takes away 55% of that. Rank and the trait forward observer change both. With somebody beside the pilot, or for the pilot himself, the picture of a drone counts: the cheap camera of an attack drone makes the error more than twice as large, a quadcopter with zoom a fifth larger, a fixed wing 40% smaller. A correction is lost when the observer goes down, when the place moves by more than 40 m, or when the mortar moves.
- **The crew** decides how close together the rounds fall, by its rank.

| | Rounds | First ones fall | Spread |
| --- | --- | --- | --- |
| 60 mm mortar, carried by the group | one for each call | at once | 9 m |
| 82 mm mortar platoon, by radio | three times three | next round | 13 m |
| 155 mm howitzers, by radio | twice three | after two rounds, or one with a clear voice | 18 m |

- **The 60 mm mortar** is for two: the gunner carries the tube, somebody beside him the rounds. Then a round costs 4 points, alone 8. Both keep their rifles. The tube weighs 6.6 kg, a high-explosive bomb 2 kg. 45 to 600 m, over cover, not out of a dugout. Anybody can fire it, one rank below his own unless he is a mortar man. There is no limit to how many the group brings.
- **By radio.** `Plan::support` says which guns a side has, how good their crews are and how often they have time. A call costs the observer 4 points, shifting the fire 2, `order::CeaseFire` ends it. From the call until two rounds after the last salvo they are busy for everybody else. Nobody gets through where a jammer runs. A computer player who calls them as soon as he sees a target wins the test mission `Hold` in 96 instead of 94 of 100 battles and `Assault` in 97 instead of 92, and 1.7 instead of 2.6 of his people are dead or missing after `Assault`.
- **Danger close.** If people of the caller's own side are too near, the first answer is `event::DangerClose` with their ids, and nothing happens. The same order with `isConfirmed` is carried out. Before the rounds fall, own people near them get down, each by his first reaction.
- **Smoke** comes from all of them. Illumination waits until there is night in the rules.

## Weather

`Weather.h`. `Plan::conditions` brings the weather of the campaign's calendar and its mud into a battle. It hits both sides alike. A drone may always fly, it only sees less and may not come back. Weather is a reason to fight in another way and never a lost battle.

| | The eye sees | A drone's camera shows | Attack drones that get through it | A drone in the air is lost in a round | Besides |
| --- | --- | --- | --- | --- | --- |
| Fog | 170 m | 35% | 60% | 8% | Thermal sights, which vehicles have, see 270 m |
| Rain and wind | 320 m | 70% | 65% | 12% | Vehicles see 85% as far. Voices and the noise of people in a wood or a trench carry 60%. Shots lose 10% more aim. Mud |
| Snow | 320 m | 80% | 80% | 8% | Voices carry 80%, shots lose 5% more aim. Whoever has walked leaves tracks: keeping still or a trench hides him no longer from a drone. A warm body stands out, however low it lies |
| Summer heat | | 90% | | | Vehicles see 75% as far, shots lose 15% more aim over hot air |

| Good for | |
| --- | --- |
| Fog | Getting close, a raid, and getting away: nobody on foot sees across a field, and hardly a drone does. Bad for whoever relies on firing far, and for men in the open near a vehicle |
| Rain and wind | Creeping up on people in a wood or a trench, who hear less. Wheels keep to the road, so that is where to wait for them. Bad for pilots and for leaders without a radio |
| Snow | One's own quadcopter, which reads the tracks. Whoever defends stays where he is from the start |
| Heat | Going for vehicles, whose crews see less |

- A good pilot loses fewer drones. The big ones with wings are lost less than a third as often.
- **Mud** comes with rain and stays under fog. Away from the road a metre costs people 5% more, tracks 20% more and wheels three times as much. Snow lies on frozen ground: 5% more for people, 10% for tracks, 60% for wheels. Even so little matters: slow attackers arrive all together instead of one wave after another.
- The rules know no time of day yet, so the whole of a hot day counts as its afternoon.

The able player of `kombat-missions` wins of 200 battles each:

| | Clear | Fog | Rain and wind | Snow | Heat |
| --- | --- | --- | --- | --- | --- |
| `Hold` | 92% | 82% | 88% | 92% | 90% |
| `Assault` | 95% | 83% | 85% | 84% | 96% |
| `Raid` | 94% | 96% | 96% | 94% | 93% |
| `Drones` | 93% | 100% | 95% | 90% | 94% |
| `FirstMorning` | 90% | 91% | 81% | 89% | 91% |

- `Assault` can be won without fighting. A player who calls his allies to push and then only ends his turns wins 92 of 100 battles on a clear day and loses somebody of his own in 11, against 96 and 85 for one who goes with them. The allied tank then puts 8 of the enemies out of the fight, and 5 of the 6 allies fall. Creeping up looks as good (94 and 24) for the same reason: three of the group get within 75 m of the square in only 22 of 100 battles. **Open:** when allies who are called go no further than the foremost of the player's own people, doing nothing wins 16 of 100 and going with them 76, so the mission would have to be weighed again.
- With 120 m for every eye, thermal sights too, he won 35% of `Hold` and 55% of `Raid` in fog. Creeping up did not mend the raid (at best 60%, with more losses).
- Off the road in the mud a vehicle finds hardly any of the places it looks at within its reach. Then it takes the way to its goal, as far as it gets (`wayRound()`), and so reaches the road. Before that the BTR of `FirstMorning` stood still at the edge of the field and fired from there, and he won 16% in rain.

Read on 27 December 2026. The numbers are ours, set to fit these:

- Fog, rain and strong wind take away most of what reconnaissance and attack drones can do, and columns used that. On foot, mud matters little ([Conflict Intelligence Team](https://notes.citeam.org/fog_of_war-en)).
- Tracks in the snow are easy to see from above, cold makes thermal cameras better, and falling snow grounds some drones. More infiltrators get through in bad weather ([The Star](https://www.thestar.com.my/news/focus/2026/01/29/no-winter-lull-in-the-age-of-drone-warfare)).
- Rain and snow bring target and ground to the same temperature. Over hot ground the air shimmers and moves the picture ([FM 34-81-1, appendix F](https://www.globalsecurity.org/intell/library/policy/army/fm/34-81-1/appf.htm)). Strong crosswind spoils the first shot, deep snow slows tracks, and frozen ground helps ([appendix J](https://www.globalsecurity.org/intell/library/policy/army/fm/34-81-1/appj.htm)).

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
- **Short steps.** There is no grid: he can move by a metre and a half or more to any free place, also right beside where he stands (`shortStep()`, `Movement.cpp`).
- **Ways to fire.** A burst costs what the weapon says. A snap shot costs 3: half the rounds, three quarters of the aim. An aimed shot costs 7: one round, twice the aim, and cover counts half. Weapons that fire one large round have only one way, and so has the shotgun, which is as quick as a snap shot anyway.
- **Sector of fire.** Watching a sector takes all the points that are left. The more there were, the more often he fires.
- **Collection points.** The leader's point lies in the rear from the start and cannot be lost. A medic can set up another one anywhere, a leader too if no medic is left (`CollectionPoints.cpp`). A casualty who is brought within 8 m of a point leaves the battle alive. A forward point is lost when an enemy comes within 15 m and none of its own side stands there.
- **Traits.** What only this person does (`Traits.h`, `Traits.cpp`). A trait is a row with what it gives and what it costs, in factors, for instance on his pace or his aim far away. A few are asked for by name in the rules. Every trait has two sides. A soldier has any number of them, and the factors multiply. No trait takes an order away from the player. `PlannedUnit::traits` brings them into a battle.
- **First reaction.** When fire comes within 30 m for the first time in a battle, or from an enemy nobody had seen, everybody there does something by himself (`Instincts.cpp`). Most hit the deck. From seasoned soldiers on, whoever has good cover only crouches. Some traits decide otherwise. It costs no points, and it ends a walk. On his own turn he does what the player says.
- **Weight.** Weapons, magazines, grenades and gear weigh what they really weigh (`tools/pc/soldiers.js`, with the sources beside the numbers). Up to 24.5 kg a soldier feels nothing. Every 4.5 kg more cost him an action point each turn, down to five. That is a fighting load of 30% of the body weight and the ten pounds that cost a seventh of the march in ATP 3-21.18, chapter 3. A rifleman with an M72 is just under it. An NLAW weighs 12.5 kg. With one missile the gunner carries 31 kg and loses one point until he has fired. With two it would be 44 kg, by the same manual a load for a march, and four points. So he brings one, and somebody strong brings the second: in the test battle the machine gunner, who is an ox and loses one point by it.
- **Magazines.** A rifle fires three bursts from one magazine, a machine gun four from a belt of 100. Snap shots take half, an aimed shot one round, suppression two bursts, so it needs that many in the gun. `order::Reload` costs 2 points, a belt 4. At the start of his turn it happens by itself if there is too little left for a burst. A rifleman has seven magazines, a machine gunner three belts. Then he needs somebody who brings him more: `order::HandOver` gives a magazine, a belt, a grenade or a launcher to anybody beside him.
- **Body armour.** Two class 4 plates stop a quarter of all rifle and machine gun hits: two from a rifle or one from a machine gun, then they are broken. A 12.7 mm bullet goes through. The vest halves the deadly wounds from splinters, but not in the lethal ring. Plates weigh 7 kg.
- **Choosing the kit.** `PlannedUnit::kit` replaces what somebody of his kind usually has, `kitOf()`. He can carry ammunition for the weapon of somebody else, or that weapon itself (`Kit::extras`, `weaponsOf()`). With the weapon of another trade his aim is 30% worse. `Loadout.h` is for a screen on which somebody chooses: `pack()` gives a person any number of anything, any mix is allowed, and `suggestedKits()` is what a test mission begins with if nobody chooses.
- **Radio.** Without one a soldier hears his leader only within 30 m.
- **Digging in.** `Works.cpp`. `order::Dig` spends all the points somebody has left on a shallow scrape: 16 points, so two turns for a regular. It stays on the map. Half finished it helps half as much, and only somebody who lies in it.
- **Trenches and dugouts** take days, so nobody digs them in a fight. The trenches of a map count, and `Plan::works` brings more of both. A dugout can be seen into, fired into and seen out of only through its entrance, 100 degrees wide. What strikes the roof does 5% of its harm, what bursts in front of the entrance about half, and what comes in through it all of it. A shell with a lethal ring of more than 9 m brings the roof down. A pilot inside sends his drones out through the entrance.
- **Leaders.** `Unit::leads`, for squad leaders and for whoever has been promoted (`Leaders.cpp`). Authority comes from rank and from the traits that help him lead. Near him (30 m), and half as much over the radio, he softens what the others' traits cost them. From half of a full grip on he also corrects a bad first reaction. He leaves a good one alone: whoever fires back lying down or from behind cover may go on. What a trait gives always stays.
- **Off the leash.** Losing somebody can make one of the player's people run wild. A close friend (`Unit::friends`) runs for two turns, as long as he sees it or hears it on the radio. A true leader, with an authority of .8 or more, makes those run who were within 30 m of him: three turns, or four from .9. No more than two people run at once, friends first and then the nearest. They run at the nearest enemy and fire when their side ends its turn, feel almost no pressure and are easier to hit. `chargeOf()` gives the red line beforehand. `order::CallBack` takes the whole turn of another leader who comes before them in the order. An authority of .5 ends it, less stops the man for this turn and halves the rest. Other leaders, whoever carries a casualty and a pilot with a drone in the air stay sensible. A lone wolf runs only for a friend.
- **Service record.** `serviceOf()` tells what each of the player's own soldiers did in the battle: shots, kills near and far, rounds under fire and pinned, wounds, casualties brought in and so on. The campaign decides from it which traits he earns or loses.
- **Giving up.** `Unit::hasGivenUp`, set by `giveUp()` (`Prisoners.cpp`): he does nothing more, sees nothing for his side, does not count for victory, and nobody can aim at him or hurt him. He puts down a casualty, and a drone of his falls. From then on he is in plain sight.
- **When somebody gives up.** `Surrender.cpp`, for the enemy's soldiers only, after the player's side has had its turn. Somebody of ours has to stand within 80 m and have him in view, and none of his own may be nearer to him than we are, within 30 m: they would only take him away again. Then his reasons count: half of his group is lost, the first of it no longer leads, he is hurt, has nothing left to fire, has no comrade within 30 m, is pinned, or has us on two sides. A conscript or reservist needs two of them, a regular three, and so on up to six for the elite. The chance is 40%, and 20% more for each further reason. In `Assault` that is one in about three battles, in `Hold` next to nobody, since few of them get that near. `Unit::nature` says how he does it (pc/words/prisoners.json, `givingUp`) and what he does when the campaign questions him. The player's own people never give up.
- **Prisoners.** `order::Capture` takes somebody who has given up from right beside him, for 4 points. From then on he walks where his guard walks, and the guard goes at 70% of his pace. The guard has his eyes on him: no snap shots, no sector, no drone and no casualty, but he can still fire in his own turn. One man watches two at most. `order::PassOn` hands a prisoner to somebody beside him, `order::LeaveBe` lets him stand where he is. At a collection point somebody else looks after him and the guard is free. Whoever leaves the map takes his prisoners along, and whoever falls leaves them where he falls. A forward point is lost with the field, and the prisoners there with it. Nobody holds back a grenade or a shell for the sake of a prisoner beside the target, since it does him no harm. If nobody looks after one and the nearest armed man within 30 m is one of his own, he is gone at the end of the round. `prisonersOf()` lists whom the player has for certain.
- **Handing on.** `Escorts.cpp`. A casualty or a prisoner gets no further in a turn than one person takes him. Whoever takes him over after that keeps his action points but cannot move until the next round (`Unit::waits`, `Refusal::HasToWait`), unless he sets him down or lets him stand. A vehicle may still take somebody on who has been carried to it, once in a turn.
- **Allies.** Units with `isAllied` belong to the player's side, but `Commander(Whose::Allies)` moves them. The player can only call to them (`order::Call`).
- **Pairs.** `Pairs.h`. The campaign says who trusts whom and who does not get on (`PlannedUnit::friends`, `grudges`). It counts only within 15 m. Beside a friend somebody reacts after half the usual distance to an enemy who crosses his front, and forgets 30% more pressure before his turn. Beside the other one it is half as far again, and 20% less. With both beside him nothing changes. `Battle::shared` notes for the campaign what they did for each other: treated him, brought him in, covered him (put an enemy out of the fight who was within 60 m of somebody pinned or with his hands full), or nearly hit him with a blast.

| Trait | Gives | Costs |
| --- | --- | --- |
| Calm under fire | First reaction: stays up and fires a burst back, which rattles the enemy | Stays up |
| Range washout | 20% more aim up to 30 m | 40% less from 100 m, and a sector of 100 m at most |
| Range star | 30% more aim from 100 m | 25% less up to 30 m |
| Ox | 80% faster with a casualty, and carries 40% more | 12% slower |
| Runner | 18% faster | 30% slower with a casualty, and carries 15% less |
| Mule | Carries 25% more | A tenth easier to hit |
| Quick hands | Reloads in half the time | 15% less aim from 100 m |
| Eagle eyes | Beside a pilot: the drone finds hidden people half as far again and hits a tenth more often | Does not notice an enemy who moves within 15 m |
| Ear for drones | Hears drones twice as far away | A bit more pressure from every round |
| Legend on the sticks | His drones hit 15% more often, and are hit 40% less | Notices 70% of the usual arc |
| Old hand | A third less pressure | Drones hit him 15% more often, and he hears them later |
| Tourniquet | Treats as fast as a medic, 90% sure | A fifth less aim when he covers a sector |
| Drag him | Lifts a casualty for one point and carries him 40% faster | Half as much pressure again when a friend goes down |
| Field engineer | Digs 60% faster | Carries 10% less |
| Forward observer | His first rounds fall almost twice as near, and he corrects faster | 15% less aim up close |
| Clear voice | Howitzers answer a round sooner, and he observes a little better | Notices 80% of the usual arc |
| Mortar man | Knows the 60 mm mortar | Finds hidden people later |
| Hunter | 35% more aim after a turn of keeping still | 10% less after walking |
| Jumpy | Finds hidden people 40% sooner | First reaction: fires wildly. Snap shot at the first glimpse, at any distance, badly aimed, even when he should hold his fire |
| Hothead | 10% more aim up close | Stays up. 30% less aim when he covers a sector |
| Reckless | Pressure hardly slows him, and a friend who goes down clears his head | Stays up. A fifth easier to hit |
| Freezes | A fifth more aim when he covers a sector | Stays as he is. From 45 pressure he does not react and loses a third of his next turn |
| Glass jaw | Half as many deadly wounds | Half as many light ones |
| Tunnel vision | 10% more aim | Notices 40% of the usual arc |
| Lone wolf | 40% less pressure when no leader is near | A leader has a third of the usual hold on him |

| Trait of a leader | What the others get | What it costs |
| --- | --- | --- |
| Leads from the front | Those beside him forget pressure faster | He is 15% easier to hit |
| Steady voice | A fifth less pressure for everybody, also over the radio | 15% less aim of his own |
| Knows his people | A much firmer grip on their flaws | Half as much pressure again on him when one of them goes down |
| Hard but fair | A friend who goes down shakes them less, most of all beside him | A weaker grip on their flaws |

| Stops | Aimed fire | Fragments from the side | Overhead |
| --- | --- | --- | --- |
| Scrape, lying down | 45% | 50% | nothing |
| Trench | 60% | 51% | 25% |
| Dugout | 50% of what comes in at the entrance | 95% | 95% |

A foot and a half of earth stops shell fragments, and two feet over timber stop an 82 mm shell that bursts on contact ([FM 5-103, chapter 3](https://www.globalsecurity.org/military/library/policy/army/fm/5-103/CH3.HTM), read on 26 December 2026). The percentages are ours.

`TestBattle.cpp` puts all of this into six small missions, and `pc/test-battle` makes them playable in a browser.

| Mission | What happens |
| --- | --- |
| `Hold` | Waves attack a village. From round 9 the player may go, or stay and beat everybody. The waves are all there are, and the last quarter gives up. The group starts in short trenches. |
| `Assault` | House by house from the west end, with the tank beside the group. The defenders lie in trenches from the start (`Plan::works`; a few trenches are empty) and fall back once seven in ten are lost. A BTR-82A comes in round 4. If nobody of the player's has come 30 m nearer to the square by then, he uses the time (`Wave::isAnswerToQuiet`): three good soldiers go round the north in round 4, three more take the square in round 6, and a pilot looks for the group while another flies attack drones from round 7. Whoever waits nine rounds behind the houses before he attacks wins 62 of 100 battles and not 92. With a quadcopter up all that time it is 86, and 1.4 of his people are dead or missing instead of 2.6: patience with eyes in the air saves people and costs battles. After round 30 brigade calls the attack off. |
| `Raid` | An unmanned howitzer stands behind a house. Destroy it with a rocket or a drone, or by ending a round beside it with no enemy near, and get out before help comes: along the near edge of the map, or the near part of either side (`Leaving.h`). |
| `FirstMorning` | The first battle of the game, after `pc/words/first_morning.json`: see below. |
| `FirstContact` | Four people, on the first morning, without body armour, against a reconnaissance vehicle and three men on foot. |
| `Drones` | The group crosses 130 m of open ground to the square and stands there for four rounds, or finds the pilots. A round on the square counts only while three of the six can still fight (`Plan::fewestToHold`), so whoever walks everybody straight there and loses four has not won. The enemy has three pilots, one who looks and two who attack, two men who guard them and one at the square. When he has no attack drone left, or nobody to fly it, the rest go (`Plan::restsOnDrones`). |

In `Hold` the 82 mm mortars answer two calls, in `Assault` they and the howitzers one each. In `Drones` the 82 mm mortars answer one.

**Leaving.** No order ends a battle at once. When a raid is done, or a plan allows it (`Plan::leaveFrom`), whoever ends a round at a way out is gone, with the casualty he carries. The battle is over when nobody is left on the field. A casualty who was neither carried out nor treated is missing. If anybody gets away, he brings those along whose bleeding was stopped. A raid whose target is gone, or an errand that is done, counts as won, even if time runs out before they are home.

**Breaking off.** `order::Retreat` ends nothing either. From then on whoever gets to a way out is gone, and the battle is lost once nobody is left. While they walk, the enemy does not win by standing on the goal.

**Errands** (`Plan::errand`, `Leaving.h`), for battles that are not about the ground:

| Errand | Done |
| --- | --- |
| `Look` | when somebody has had the goal in sight for two rounds, from no more than 130 m. A drone with a good camera counts, the cheap one of an attack drone does not |
| `Search` | when somebody gets to the goal, for a man who may not be there |
| `Fetch` | when somebody gets to one of those in `Plan::sought`, who have been lying out there since before the battle. Each of them is home when he has been carried out |

**Noticed.** `Battle::isNoticed` says whether the enemy has seen the player's people at the end of a turn before they struck.

**A civilian** (`PlannedUnit::isUnarmed`), such as a war reporter, has no weapon. The computer moves him with the way `Follow`: he stays so many metres behind the player's people, and no call moves him.

**Parked vehicles.** `ParkedVehicles.h`. `Plan::parked` puts vehicles on the map that belong to nobody. They see nothing, are no enemy, and count for nobody.

- `order::GetIn` puts one soldier into it for 3 points: at the wheel, at the gun, in another seat of the crew, or along for the ride. It drives in the same turn, half as far, and fires from the next one on.
- Anybody can take the wheel or the gun. Whoever has not learned it (`PlannedUnit::drives`, `guns`) does it almost as badly as somebody with a serious wound: a regular ends up as much as a quarter of the way off, 31 m at most, and aims 40% worse.
- Somebody with a casualty or a prisoner can only ride along, and they come with him. At a collection point the casualty is safe, and `order::Lift` takes him out from beside the vehicle.
- The people inside stay who they are. What comes through the armour wounds one of them by the usual hidden roll, and whoever goes down lies in there. If the vehicle is destroyed they climb out, half of them hit. If it blows up, hardly anybody does.
- The player's allies fire at it when it moves in front of them, until `order::TellAllies`: 2 points and a radio that no jammer drowns.
- Whoever has driven or fired in his seat has no time left when he climbs out, so nobody does two jobs in one turn.
- What it does goes into the service records of those inside: shots and kills are the gunner's, or the commander's with the machine gun on the roof, and a casualty whom it brings in is the driver's.
- When the last one gets out it belongs to nobody again. Driven to a way out it is gone with everybody in it, and the campaign finds it in `takenVehicles()`. If it cannot drive, or nobody sits at the wheel, it stays, and they have to get out and walk.

**The first morning.** `Plan::scriptedHit` holds the only hit in the game that is decided beforehand. It names the round, the person, and the windows from which it may come. The first window counts that nobody of ours is within 25 m of and that has him in view. When the round begins an enemy is there, he has fired, and the man goes down with a serious wound that nobody rolls for. `event::HitAsWritten` comes first, so that the camera can stay on him. Everybody near him throws himself down. If he is down already, has left or sits in a vehicle, nothing happens. From then on nothing is scripted: he bleeds for four rounds and can be saved, and the man at the window is an enemy like any other. The battle is open until he is beaten and the man on the ground has been treated or has died, so winning the fight does not save him. Enemies who are beaten before that go back where they came from.

In `FirstMorning` the four are at the school. A BTR-82A of a reconnaissance patrol comes down the road with four men, and they turn back as soon as they lose something. The hit comes in round 5, two rounds after the vehicle has reached the bend. The able player lets it come that far, uses every rocket, keeps the window's head down and sends the medic. He wins about 90% of the battles and saves Zakhar in about as many, and one who does nothing loses them all. Whoever wins the fight and leaves him lying loses him four rounds after the hit.

## The enemy

The computer runs the enemy and the player's allies by the same code (`Commander.h`). It gives the same orders as a player, sees only what its side sees, and remembers for three rounds where somebody was and whether he fired. It never rolls the dice in advance. One thing is left from the phone game: a howitzer's shot is heard, so a drone that hunts them knows where one has fired this round. A gun that moves after its shot is safe from that.

A plan sorts units into bands (`Bands.h`), and each band has a way to fight. Once a round `Tactics.cpp` tells everybody in it what to do. The numbers are at the top of that file and are ours. The other files choose the single moves and shots; `Commanding.h` lists them.

| Way | What they do | In `docs/ENEMY_TACTICS.md` |
| --- | --- | --- |
| `Defend` | Each watches ground that nobody else does. They open fire at 150 m, unless they are under fire already. Conscripts fall back after losing 30%, veterans after 70%, and a machine gun leaves last. Seasoned soldiers throw the enemy out of a position that he has just taken. | Part 2, in defence |
| `Probe` | Badly trained men go straight on, three at a time. Their task is to find out who shoots. | Part 2, order of an attack |
| `Assault` | Can wait behind a probe until two of the player's people have fired, or for four rounds. Then the machine guns hold heads down while the others move behind smoke and throw grenades. When one half is 50 m ahead, they change over. Without their leader they fight one by one. | Part 2, order of an attack |
| `Infiltrate` | Slowly, bent low, from cover to cover and out of sight. They do not fire. When most of them have gathered at their meeting place, they attack from there. | Part 3, one attack step by step |
| `Column` | Down the road at walking pace, vehicle first, as if nobody were there. An ambush costs them a round before they fire back over any distance, and then they attack. | Part 1 |
| `Fly` | A drone team (`Flights.cpp`). One pilot looks from above and keeps 150 m from the people he watches. The others launch only when somebody has been seen in this round or the last, each after other people. | Part 3 |
| `Withdraw` | Machine guns fire, others throw smoke, and all of them go. | |
| `Follow` | Stays behind the player's people. For civilians. | |

- An attack by a drone of a team takes three rounds: up, to 100 m from the place, and then down on whoever can still be seen there. So the other side always has a turn in which it can hear the drone and do something. If nobody shows himself, it looks from nearer, and goes home after two more rounds. The pilot needs two rounds before the next launch.
- A strike must promise to put down a fifth of a man on average, the last drone of a pilot two fifths. Somebody who lies in a trench is not worth one, somebody who walks in the open is.
- Nobody is ready for his first enemy. In the round in which guards first see somebody they fire only within 60 m, and so does a vehicle in the round in which it arrives.
- A vehicle that has moved in this round does not fire its big gun at people. Whoever sees it drive up has a turn to do something about it.
- Guards who expect nobody (`PlannedUnit::holdsFire`) cover no sector and fire no snap shots until somebody is seen. After that everybody knows.
- Whoever defends and still holds his fire throws no smoke either.
- Allies stay where they are until the player calls them, and let the enemy come within 150 m. A tank that is called drives or fires in the same round, even if nobody has found the enemy yet. If he never does anything, they still win `Hold` for him in about one battle of five.
- Rank changes behaviour, not only aim. Conscripts and reservists never take aimed shots. Seasoned soldiers first hit whoever they have seen firing, the more often the sooner.
- Whoever has taken the ground, held it for longer than would win the battle and sees nobody looks for the rest, place by place, the nearest first. Good soldiers go by halves, and one half always covers the other. The others are sent three at a time, straight on, while machine guns and vehicles watch from where they are. Nobody knows where the hidden ones lie.
- If the player's people draw back, seasoned soldiers go after them. The others take the ground and stay there.
- Riflemen carry a smoke grenade, the RDG-2. It smokes for 60 to 90 seconds and lays a screen up to 30 m long ([RDG-2](https://en.wikipedia.org/wiki/RDG-2)).

The share of losses at which each rank gives way, and all distances, are ours. No source gives numbers for them.

`kombat-missions` plays each mission computer against computer many times, see `pc/tests/README.md`.
