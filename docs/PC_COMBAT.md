# Combat in the PC version

What the PC version adds to the phone game's rules. Agreed with Nicholas on 26 December 2026. A battle has a `RuleSet`: with `Phone` none of this exists, and recorded phone battles must still give the same result to the last digit.

| What | Where in `pc/KombatWar/Source/KombatRules` |
| --- | --- |
| Fire in the enemy's turn | `Reactions.h`, `Reactions.cpp` |
| What armour stops | `Protection.cpp` |
| Wounds, seats, panic | `Crews.h`, `Crews.cpp` |
| How rank changes all of it | `Ranks.cpp` |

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

## People inside

- A hit that comes through may strike one of the crew: 25 to 30% for bullets, bursts and darts through thin armour, 60% for shells and missiles. From the side, rear or top it may be somebody of the squad riding inside instead.
- A wound is light, serious or deadly. Two light ones make a serious one. Wounds heal after the battle. The dead stay dead, and a new crewman costs a point.
- **Driver:** the vehicle is as fast as ever but stops short, rolls past or drifts off, by up to 35% of the way or 45 m at worst (`strayOf()`).
- **Gunner:** loses up to half of his aim. **Commander:** the vehicle sees up to 30% less and reacts later. **Loader:** without one a howitzer fires every other turn.
- Nobody at the wheel or the gun means no driving or no firing. `order::Swap` puts somebody else there. It takes the whole turn, and he is not as good at it.
- **Rank decides how much it matters.** The same graze costs an elite driver a fifth of what it costs a conscript. After a serious hit half of all conscript crews and a quarter of reservist crews abandon the vehicle.
