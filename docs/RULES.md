# Kombat-War rules

Everything needed to rebuild the game's rules in another engine. The code is in `bf/core/`, the numbers for units and weapons in `bf/data.js`. The tables here are written by `node docs/generate-tables.js`; do not edit them by hand.

To check another version against this one, start both from the same faction and seed, feed in the same orders, and compare the states (see [Replays](#replays)).

## Conventions

- Distances are metres. `x` runs across the map (0 to 1000), `z` runs down it (0 to 1400), height is up.
- Angles are radians, clockwise seen from above. Angle 0 looks towards -z, so forward is `(sin a, -cos a)` and the bearing from A to B is `atan2(B.x - A.x, A.z - B.z)`.
- Side 0 starts at the bottom (large z), side 1 at the top. Turning the map halfway round, `(x, z) -> (1000 - x, 1400 - z)`, swaps the sides exactly.
- `clamp(v, a, b)` limits v to a..b. `trunc` drops the fraction. Numbers are 64-bit floats, except the height, slope, ground cost and reach tables, which are 32-bit floats.

## Dice

All luck comes from one 32-bit generator (mulberry32). Its state `rng` is part of the battle state and starts at the seed. All steps are on unsigned 32-bit integers with wrap-around; `imul` is 32-bit multiplication and `>>>` an unsigned shift.

```
rng = rng + 0x6D2B79F5
t   = imul(rng xor (rng >>> 15), rng or 1)
t   = t xor (t + imul(t xor (t >>> 7), t or 61))
random = (t xor (t >>> 14)) / 4294967296        // 0 up to but not including 1
```

Seed 1 gives 2693262067, 11749833, 2265367787 before the division. `spread` below means `0.85 + 0.3 * random`. The rules name every draw in the order it is made; keep that order.

## Map

There are five maps, described in `maps.js`. The rules work on one at a time, put in place with `useMap(id)`; `state.map` names the map of a battle. The tables below list the river map. `node tools/export-maps.js` writes all of them as files for other engines.

Buildings block sight up to 8 m, or `3 * storeys + 2` m above two storeys. Slag heaps (`HEAPS`) are cones: with `u = clamp(1.12 - distance / radius, 0, 1)` they add `height * (u < 0.12 ? u² / 0.24 : u - 0.06)`.

**Things** (`PROPS`, sizes in `PROP_KINDS` times 1.6): the cell under a solid one, and for long ones the cells under both ends, is an obstacle that nobody on the ground can enter. A soldier within 3 m of one, or inside a crater, has 0.35 cover.

The lookup tables use cells of 5 x 5 m: 200 across, 280 down. The cell of a point is `trunc(x / 5), trunc(z / 5)`, clamped to the map. A cell's kind and slope are taken at its centre.

River: its middle is at `riverZ(x) = 700 + 0.42 (x - 500) + 55 sin((x - 500) / 135)`. Distance to it is `riverD = 0.87 |z - riverZ(x)|`.
Main road: a line through `(500 + 80 sin((z - 700) / 175), z)` for z = 0, 20, 40 ... 1400.

Kind of ground, first match wins:

| Kind | Where |
| --- | --- |
| building | inside a house's turned rectangle |
| bridge | within 8 m of a bridge in x and 36 m in z |
| water | `riverD < 17` |
| road | within 6 m of a road line |
| trench | within 4 m of a trench line |
| woods | inside a wood, or within 7 m of a tree line |
| mud | inside a mud patch |
| field | anywhere else |

Woods and mud are ovals with a wavy edge. A point is inside if `((x - cx) / (rx w))^2 + ((z - cz) / (rz w))^2 < 1`, where `w = 1 + 0.13 cos(6 atan2(z - cz, x - cx) + min(cx, 1000 - cx))`.

Terrain height, sampled at every cell corner and blended bilinearly between them:

```
h = 6 + 1.6 cos((x - 500) / 61) cos((z - 700) / 83) + 1.1 cos((x - 500 + 0.7 (z - 700)) / 37)
      + sum over hills of height * exp(-distance^2 / radius^2)
t = clamp((riverD - 17) / 60, 0, 1);  ease = t^2 (3 - 2t)
bed = riverD < 21 ? 3.4 clamp((21 - riverD) / 8, 0, 1) : 0
height = 2.2 + (h - 2.2) ease - bed
```

A unit stands at 3.6 m on a bridge, 1.2 m on water, and at the terrain height elsewhere. Slope is the length of the height difference over 10 m in x and in z, divided by 10.

<!-- table:map -->
| Shape | Values |
| --- | --- |
| WOODS [x, z, radius x, radius z] | [250,1130,95,60]<br>[130,980,70,95]<br>[820,1190,110,65]<br>[330,830,60,45]<br>[690,860,62,48]<br>[900,930,60,50]<br>[90,760,55,60]<br>[470,960,34,26]<br>[560,1290,45,26]<br>[750,270,95,60]<br>[870,420,70,95]<br>[180,210,110,65]<br>[670,570,60,45]<br>[310,540,62,48]<br>[100,470,60,50]<br>[910,640,55,60]<br>[530,440,34,26]<br>[440,110,45,26] |
| LINES (tree lines) [x, z] points | [[420,1160],[700,1175]]<br>[[580,240],[300,225]]<br>[[60,1240],[330,1265]]<br>[[940,160],[670,135]]<br>[[700,960],[840,985]]<br>[[300,440],[160,415]]<br>[[575,850],[640,940]]<br>[[425,550],[360,460]] |
| TRENCHES [x, z] points | [[360,905],[400,890],[430,900],[470,885]]<br>[[640,495],[600,510],[570,500],[530,515]]<br>[[590,1000],[625,985],[660,1000]]<br>[[410,400],[375,415],[340,400]] |
| MUD [x, z, radius x, radius z] | [440,790,55,30]<br>[280,700,50,34]<br>[740,1110,48,34]<br>[620,800,36,24]<br>[380,1000,40,26]<br>[560,610,55,30]<br>[720,700,50,34]<br>[260,290,48,34]<br>[380,600,36,24]<br>[620,400,40,26] |
| HILLS [x, z, radius, height] | [180,1090,130,14]<br>[860,1090,150,17]<br>[600,1160,120,7]<br>[400,900,110,8]<br>[760,880,90,11]<br>[60,880,110,12]<br>[820,310,130,14]<br>[140,310,150,17]<br>[400,240,120,7]<br>[600,500,110,8]<br>[240,520,90,11]<br>[940,520,110,12] |
| HOUSES [x, z, half width, half length, turn, storeys] | [455,745,13,9,0.3,1]<br>[503,769,10,15,0.2,1]<br>[432,778,9,13,0.1,1]<br>[569,801,14,10,-0.2,2]<br>[440,710,10,12,0.5,1]<br>[521,803,11,9,0,1]<br>[608,744,9,12,0.4,1]<br>[585,718,10,10,0.1,2]<br>[338,969,14,10,0.6,1]<br>[340,1028,9,9,0.6,1]<br>[800,1020,18,11,0.1,1]<br>[835,1010,9,12,0.1,1]<br>[650,1025,12,9,-0.1,1]<br>[545,655,13,9,0.3,1]<br>[497,631,10,15,0.2,1]<br>[568,622,9,13,0.1,1]<br>[431,599,14,10,-0.2,2]<br>[560,690,10,12,0.5,1]<br>[479,597,11,9,0,1]<br>[392,656,9,12,0.4,1]<br>[415,682,10,10,0.1,2]<br>[662,431,14,10,0.6,1]<br>[660,372,9,9,0.6,1]<br>[200,380,18,11,0.1,1]<br>[165,390,9,12,0.1,1]<br>[350,375,12,9,-0.1,1] |
| BRIDGES | {"x":500,"z":700}<br>{"x":190,"z":528.651}<br>{"x":810,"z":871.349} |
| ROADS other than the main road [x, z] points | [[190,575],[185,640],[200,740],[235,850],[300,960],[380,1040],[565.998,1080]]<br>[[810,825],[815,760],[800,660],[765,550],[700,440],[620,360],[434.002,320]]<br>[[565.998,1080],[640,1050],[760,1040],[880,1080],[1000,1090]]<br>[[434.002,320],[360,350],[240,360],[120,320],[0,310]]<br>[[190,575],[180,480],[130,380],[60,300],[0,280]]<br>[[810,825],[820,920],[870,1020],[940,1100],[1000,1120]] |
<!-- end:map -->

## Units

<!-- table:units -->
| id | Name | Side | hp | Armour front / side / rear / roof | move | drive | swims | seats | sight | radar | high | sense | eye | size |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| t64 | T-64BV | UA | 100 | 70 / 38 / 22 / 20 | 300 | track |  |  | 430 |  |  | 2 (Older day and night sights) | 2.4 | 4.5 |
| t90 | T-90M 'Proryv' | RU | 100 | 84 / 52 / 28 / 36 | 300 | track |  |  | 450 |  |  | 4 (Thermal sights and digital fire control) | 2.4 | 4.8 |
| btr | BTR-82A | RU | 70 | 16 / 8 / 6 / 5 | 380 | wheel | yes | 7 | 400 |  |  | 3 (Thermal gunner’s sight) | 2.8 | 4.6 |
| mtlb | MT-LB | UA | 65 | 10 / 7 / 6 / 4 | 360 | track | yes | 11 | 360 |  |  | 1 (Basic periscopes only) | 2 | 4.2 |
| bohdana | 2S22 Bohdana | UA | 55 | 6 / 4 / 4 / 3 | 260 | wheel |  |  | 260 |  |  | 1 (Relies on others to find targets) | 3 | 6 |
| fpv | FPV Fiber-Optic Drone | UA | 10 | 0 / 0 / 0 / 0 | 520 | air |  |  | 480 |  |  | 3 (Live camera) | 45 | 2 |
| ghoul | FPV Ghoul (Upyr) | RU | 10 | 0 / 0 / 0 / 0 | 480 | air |  |  | 460 |  |  | 3 (Live camera) | 45 | 2 |
| lancet | Lancet-3 | RU | 12 | 0 / 0 / 0 / 0 | 750 | air |  |  | 560 |  |  | 4 (Stabilised camera with target tracking) | 60 | 2.4 |
| bradley | M2 Bradley | UA | 95 | 32 / 20 / 9 / 6 | 340 | track |  | 6 | 440 |  |  | 4 (Thermal sight for gunner and commander) | 3 | 4.6 |
| bmd4 | BMD-4 | RU | 60 | 12 / 7 / 6 / 4 | 380 | track | yes | 6 | 430 |  |  | 4 (Thermal sights for gunner and commander) | 2.5 | 4.4 |
| gepard | Flakpanzer Gepard | UA | 75 | 14 / 10 / 8 / 4 | 310 | track |  |  | 360 | 750 |  | 5 (Search radar finds drones 750 m away) | 3.2 | 4.8 |
| msta | 2S19M2 Msta-SM2 | RU | 72 | 10 / 8 / 6 / 4 | 240 | track |  |  | 260 |  |  | 1 (Relies on others to find targets) | 3 | 5.6 |
| leleka | Leleka-100M2R | UA | 10 | 0 / 0 / 0 / 0 | 600 | air |  |  | 680 |  | yes | 5 (25x zoom camera with target tracking) | 70 | 2.6 |
| zala | ZALA 421-16E2 | RU | 10 | 0 / 0 / 0 / 0 | 640 | air |  |  | 660 |  | yes | 5 (Stabilised zoom camera) | 70 | 2.6 |
| stugna | Stugna-P | UA | 3 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 420 |  |  | 3 (Thermal sight on the launcher) | 1.7 | 4 |
| kornet | 9M133 Kornet | RU | 3 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 420 |  |  | 3 (1PN79 thermal sight) | 1.7 | 4 |
| verba | 9K333 Verba | RU | 2 men x 100 | 0 / 0 / 0 / 0 | 120 | foot |  |  | 330 | 550 |  | 3 (Infrared sight finds drones 550 m away) | 1.7 | 4 |
| uaSquad | Ukrainian rifle squad | UA | 6 men x 100 | 0 / 0 / 0 / 0 | 120 | foot |  |  | 330 |  |  | 2 (Eyes, ears and binoculars) | 1.7 | 5 |
| ruSquad | Russian motor rifle squad | RU | 6 men x 100 | 0 / 0 / 0 / 0 | 120 | foot |  |  | 330 |  |  | 2 (Eyes, ears and binoculars) | 1.7 | 5 |
| fpvTeam | FPV drone team | UA | 2 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 330 |  |  | 3 (Sees through the drone while it flies) | 1.7 | 4 |
| ghoulTeam | Ghoul drone team | RU | 2 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 330 |  |  | 3 (Sees through the drone while it flies) | 1.7 | 4 |
| lancetTeam | Lancet drone team | RU | 2 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 330 |  |  | 3 (Sees through the drone while it flies) | 1.7 | 4 |
| lelekaTeam | Leleka drone team | UA | 2 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 330 |  |  | 3 (Sees through the drone while it flies) | 1.7 | 4 |
| zalaTeam | ZALA drone team | RU | 2 men x 100 | 0 / 0 / 0 / 0 | 110 | foot |  |  | 330 |  |  | 3 (Sees through the drone while it flies) | 1.7 | 4 |
<!-- end:units -->

A squad is six soldiers with 100 hp each. Each man has an offset from the squad's middle, set by the squad's shape (see Squads). It is alive while one soldier is. `health` is hp left over full hp, or soldiers standing over six.

Starting forces. Their places are worked out by `lineUp`, see [Set-up](#set-up). Side 1 gets its places turned halfway round. Side 0 faces 0, side 1 faces pi. Units are created and numbered from 1 in this order, side 0 first.

<!-- table:forces -->
| Side | Unit | Battle |
| --- | --- | --- |
| UA | t64 | both |
| UA | mtlb | both |
| UA | uaSquad | both |
| UA | uaSquad | both |
| UA | bohdana | both |
| UA | fpvTeam | both |
| UA | fpvTeam | both |
| UA | uaSquad | full only |
| UA | bradley | full only |
| UA | stugna | full only |
| UA | gepard | full only |
| UA | lelekaTeam | full only |
| RU | t90 | both |
| RU | btr | both |
| RU | ruSquad | both |
| RU | ruSquad | both |
| RU | ruSquad | both |
| RU | ghoulTeam | both |
| RU | lancetTeam | both |
| RU | bmd4 | full only |
| RU | kornet | full only |
| RU | verba | full only |
| RU | zalaTeam | full only |
| RU | msta | full only |
<!-- end:forces -->

## Set-up

`deploy.js`. Each side starts in the last eighth of its end of the map (175 m), at least 20 m from the edges. `lineUp` gives every unit a place there: vehicles at z = 1242.5, soldiers at 1287.5, drone teams at 1332.5, howitzers at 1367.5, each as near to x = 502.5 as it finds free field or road, 40 m apart.

**Flank.** Village, tree lines and slag heaps have a covered place further forward on the wing: a circle of 60 m, `flank` in `maps.js`, for side 0. At most 2 units of a side may start there, no howitzers. When a battle is made on such a map, side 1 draws one die; below 0.5 its first two rifle squads start on its flank.

**The set-up phase** belongs to side 0 and is optional. It is made of orders, so it replays with the battle:

- `{ do: 'setup' }`, only as the very first order. `state.setup` is true and nobody has a turn.
- `{ do: 'place', unit, x, z }` puts a unit in the starting area or on the flank, on ground it can stand on and not against another unit. It faces what it should guard.
- `form`, `board` and `unload` work for all units of side 0, cost nothing, and boarding needs no walking.
- `{ do: 'begin' }` ends it and rolls the first round's turn order with fresh dice.

## Crews

`crews.js`. Every ground unit has a crew with invented names, leader first, one for each of the unit's `JOBS`. In a squad, name i is soldier i. Names are drawn with dice of their own, seeded from the battle, and never change its course. The first unit of a kind on each side is led by its hero (`HEROES`) if there is one.

The leader has one trait. It is lost when he falls.

| Trait | Effect |
| --- | --- |
| `eyes` | +2 initiative |
| `aim` | +10% of the chance to hit |
| `legs` | 15% more movement, rounded |
| `calm` | never "Surprised" |
| `out` | the whole crew gets out of a destroyed vehicle |

When the first man of a missile or drone team falls, another takes over (`relief`) and hits 20% less often. When a vehicle is destroyed, each of its crew gets out with a chance of 0.6, one die each, after those riding in it. `state.fallen` lists everyone killed, `state.escaped` the crews that got out. They leave the battle.

## Drone pilots

`pilots.js`. No battle starts with a drone in the air. A kind with `drones: { k, n }` is a team of two on foot that brings n drones: five FPV, four Ghoul, two Lancet, Leleka or ZALA.

- `{ do: 'launch', unit: team }` takes the team's action. The drone appears 12 m in front of it, joins the group at once and has half its flight distance. It takes over the team's trait, experience and `relief`.
- While a drone is up, its team has no turn and does not roll for initiative. The drone rolls instead. A team can fly only one.
- When the drone is gone, the team is back in the next round's order. If its drone was launched in this same turn, it can still use the rest of its turn.
- `{ do: 'recall', unit: drone }` puts it back in the pack, if the straight way home is no longer than the distance it has left.
- If the whole team falls, its drone falls at once. What a drone destroys counts for its team.

## Rounds and turn order

At the start of every round each living unit rolls for initiative, in the order of the unit list. Each unit draws a d4, then a tie-breaker.

| Reason | Points |
| --- | --- |
| Sensors | the unit's `sense` |
| Roll | `1 + trunc(4 * random)` |
| Eyes on: it sees an enemy itself | +4 |
| Shared spot: only a teammate sees one | +2 |
| Surprised: an enemy sees it, and its side sees none of the enemies that do | -4 |
| In smoke: within a cloud's radius + 8 m | -2 |
| Experience: | the unit's rank |
| High ground: terrain above 13 m, not drones | +1 |

Scores are sorted high to low; for equal scores the higher tie-breaker goes first. Neighbours in the order from the same side form a group and act together in any order. The entry of a unit that has died stays in the order, so a group never grows during a round.

When a group starts, each of its units gets its full `move`, one action (`main`), one bonus action (`bonus`), and is no longer `loud` or `moved`. Other units are not touched, so a unit that fired stays loud until its own next turn.

Ending a turn starts the next group that has a living unit. If a group loses its last unit during its own turn, it has no active units but still has to end its turn. When the order is used up, the round ends:

1. The round number goes up by one.
2. Every smoke cloud loses one round; clouds at 0 are gone.
3. If exactly one side has a ground unit within 75 m of (500, 700), that side gains one bridge round.
4. Victory is checked. If nobody has won, a new order is rolled.

## Victory

Checked after every shot and at the end of every round:

- A side with no ground units left loses. Drones do not count. If neither side has any, side 0 wins.
- 5 bridge rounds win. They need not be in a row.
- After round 25, the side with the higher `100 * bridge rounds + sum of health of its units` wins; a tie goes to side 0.

## Movement

A unit spends metres. A move costs its length times the cost of the ground, and what is left can be spent later in the same turn. With less than 3 m left a unit cannot move.

| Drive | field | mud | woods | trench | road | bridge | water | building |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| track | 1 | 1.5 | 2.4 | 1.6 | 0.7 | 0.7 | no | no |
| wheel | 1.2 | 2.8 | 3.5 | 3 | 0.5 | 0.5 | no | no |
| foot | 1 | 1.5 | 1.25 | 1 | 0.9 | 0.9 | no | no |
| air | 1 | 1 | 1 | 1 | 1 | 1 | 1 | 1 |

Multiply by `1 + slope` on foot and `1 + 1.8 slope` for vehicles. Vehicles that swim cross water at a flat 3. Drones always pay 1.

**Reach.** A cheapest-path search runs over the cells from the unit's own cell. Steps go to the 8 neighbours (length 1 and 1.414 cells) and the 8 knight's moves (2.236). A step costs `length * 5 * average of the two cells' costs`; a closed starting cell counts as 1. A diagonal step needs both cells beside it open. A knight's move needs open the cell halfway along its long side (straight) and the diagonal cell next to the start. Cells are processed in bins 2 m of cost wide, in the order they were added, and a cell is improved only by more than 0.01 m. Directions are tried in the order of `DIRS` in `movement.js`. A drone's reach is the plain distance between cell centres.

**Enemies in the way.** For ground units, cells whose centre is within `0.9 * (size + size)` of a visible enemy ground unit are closed.

**Stopping place.** The point asked for, if its cell is in reach and no other unit is closer than the two sizes added together (drones only mind drones, ground units only ground units). If not, the centre of the nearest cell that qualifies.

**Path.** The cells of the search are joined into a line that starts at the unit and ends at the exact point asked for. It is then straightened: from each point, take the furthest of the next 60 points that a straight leg reaches for no more than 1.02 times the cost of the line in between, plus 0.5 m. A leg's cost is its length times the average ground cost, sampled at the middle of pieces of at most 2.5 m; a closed sample closes the leg. A path that ends less than 1.5 m away is no move.

**On the way.** Ground units look around every 7.5 m of path:

- If the next step comes within `0.85 * (size + size)` of any enemy ground unit, and closer to it than where the move began, the unit stops at the last place it could stand ("Way blocked"). If there was none, the order is refused.
- On every second look and at each bend, if it sees an enemy that its side did not see when the move began, it stops there ("Contact!").

An early stop costs only the part travelled. The hull ends up facing along the last leg.

## Squads

A squad takes one of four shapes around the place it is sent to, and forms up again after every move. It faces the nearest enemy its side sees, else the bridge, else the enemy's side of the map.

| Shape | Men stand |
| --- | --- |
| `cover` (default) | in trench posts, on the sheltered side of walls and in woods within 18 m; in the open, a loose line 18 m wide |
| `line` | side by side, 4 m apart |
| `spread` | 7 m or more apart, 30 m wide |
| `stack` | tight along the sheltered side of a building within 18 m, else in a narrow column |

If fewer than half the men find shelter, the shape for open ground is used. Nobody stands in water or inside a building. A move may name a new shape for free. Changing shape on the spot costs 10 m of movement; a facing may be given.

### Riding

A vehicle with `seats` carries one squad. Boarding costs the squad 15 m of movement and must be done from within 30 m; the order walks the squad up first if needed. A squad on board is not on the field: it cannot be seen, shot at or fire.

The vehicle lets the squad out within 25 m, in its own turn. If the squad boarded during its own turn this round, it has no movement left. Otherwise it joins the vehicle's group at once with half its movement and both actions. When the vehicle is destroyed, each man gets out with a chance of 0.5.

## Drones, air defence and missile teams

- **Spotter drones** (`high`) carry no weapon and fly too high for anything but `antiAir` weapons. Artillery without its own guidance scatters half as far, and hits with 1.4 times the chance, when a spotter drone of its side has the target within its sight range and a clear line to it.
- **Air defence** finds drones as far as its `radar` range instead of half its sight. Its `antiAir` weapon keeps 0.7 of its chance to hit against them, at any range it has. Every other weapon keeps 0.15 and must be within 200 m. A drone that dives on a target within 280 m of an enemy unit with an `antiAir` weapon, ammunition left, has its chance multiplied by 0.7 for each. `airOnly` weapons cannot be fired at anything on the ground.
- **Missile teams** need `setup` metres of movement left to fire, which the shot uses up. A `quiet` weapon does not make its unit loud.
- **Battle size**: a skirmish uses the first units of the list below, a full battle all of them.

## Sight and shared spotting

`observer` sees `target` if the target is in range and the line between them is clear.

- Range is the observer's `sight`. For a drone target it is the observer's `radar`, or half its `sight` if it has none.
- A unit that is not loud is hidden, and only seen from closer: vehicle in woods 160 m, soldier in woods 90 m, soldier in a trench 130 m. A drone looks down on them and finds them from 260, 150 and 300 m.
- A squad is seen as soon as one of its standing men is; each man is tested where he stands. A squad looks from two of its men: the one nearest to the target and the one furthest out to the side of him.
- Firing makes a unit loud.

**Clear line.** From the observer's `eye` height above where it stands to the target's body height: 1.3 m for a squad, 2 m for a vehicle, 20 m for a drone, 60 m for a spotter drone, 1 m for a point on the ground. The line is tested at equal steps of at most 6 m, ends not included. It is blocked by:

- terrain more than 0.3 m above the line;
- a building, if the line is less than 8 m above the terrain there;
- woods, once more than 32 m of the line has passed less than 9 m above the terrain in them;
- smoke, if the line passes within 0.85 of a cloud's radius (seen from above) and its lower end is below 25 m above height zero.

**Shared spotting.** A side sees everything that any of its units sees, at once. This is what makes forward units valuable:

- Weapons with need `spot` (howitzer shells, drone dives) may fire at any enemy their side sees, whether or not the firing unit can. A drone or squad near the front can therefore find targets for a howitzer in the rear. When the last spotter dies or loses sight, the target can no longer be fired at.
- Weapons with need `los` also need their own clear line to the target. A teammate's sight lets such a unit fire beyond its own sensors' range, but never through a hill, building, wood or smoke.
- `spottersOf(state, side, target)` lists the units that see a target, nearest to it first. `forecast().spotter` is the id of the first one when the firing unit cannot see the target itself; otherwise it is null.

## Firing

<!-- table:weapons -->
| Unit | id | Name | slot | range | min | need | acc | shots | dmg | pen | blast | scatter | ammo | Flags |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| t64 | ap | 3BM42 armour-piercing dart | main | 700 |  | los | 0.92 | 1 | 70 | 82 |  |  | no limit | dart |
| t64 | heat | 3BK18M shaped charge | main | 600 |  | los | 0.85 | 1 | 62 | 72 | 3 / 6 / 10 |  | no limit |  |
| t64 | he | 3OF26 high-explosive | main | 700 |  | los | 0.85 | 1 | 45 | 24 | 10 / 20 / 34 |  | no limit | area |
| t64 | atgm | 9M112 Kobra missile | main | 1000 | 100 | los | 0.8 | 1 | 75 | 80 | 3 / 6 / 10 |  | 2 | flat |
| t64 | coax | PKT 7.62 mm coaxial | bonus | 350 |  | los | 0.5 | 5 | 6 | 3 |  |  | no limit | mg |
| t64 | hmg | NSVT 12.7 mm roof gun | bonus | 420 |  | los | 0.45 | 3 | 14 | 11 |  |  | 6 | mg |
| t64 | smoke | 902B Tucha smoke | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| t90 | ap | 3BM60 armour-piercing dart | main | 750 |  | los | 0.94 | 1 | 70 | 95 |  |  | no limit | dart |
| t90 | heat | 3BK31 shaped charge | main | 600 |  | los | 0.87 | 1 | 62 | 78 | 3 / 6 / 10 |  | no limit |  |
| t90 | he | 3OF82 programmable airburst | main | 700 |  | los | 0.87 | 1 | 40 | 20 | 10 / 22 / 38 |  | no limit | area, airburst |
| t90 | atgm | 9M119M1 Refleks missile | main | 1100 | 100 | los | 0.88 | 1 | 78 | 92 | 3 / 6 / 10 |  | 2 | flat |
| t90 | coax | PKTM 7.62 mm coaxial | bonus | 350 |  | los | 0.5 | 5 | 6 | 3 |  |  | no limit | mg |
| t90 | hmg | 12.7 mm remote gun | bonus | 420 |  | los | 0.45 | 3 | 14 | 11 |  |  | 6 | mg |
| t90 | smoke | Smoke grenade launchers | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| btr | ap | 2A72 30 mm armour-piercing | main | 550 |  | los | 0.7 | 3 | 18 | 26 |  |  | no limit |  |
| btr | he | 2A72 30 mm high-explosive | main | 600 |  | los | 0.72 | 3 | 10 | 9 | 2 / 4 / 7 |  | no limit | area |
| btr | coax | PKTM 7.62 mm coaxial | bonus | 350 |  | los | 0.5 | 5 | 6 | 3 |  |  | no limit | mg |
| btr | smoke | 902V Tucha smoke | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| mtlb | pkt | PKT 7.62 mm turret gun | main | 350 |  | los | 0.5 | 7 | 6 | 3 |  |  | no limit | mg |
| bohdana | he155 | 155 mm high-explosive | main | 1500 | 200 | spot | 0.45 | 1 | 75 | 48 | 15 / 30 / 50 | 28 | 4 | area, arc, still |
| bohdana | excal | M982 Excalibur guided shell | main | 1500 | 200 | spot | 0.93 | 1 | 80 | 52 | 15 / 30 / 50 | 4 | 1 | area, arc, still, flat |
| bohdana | smoke155 | 155 mm smoke shell | main | 1500 | 150 | any |  |  |  |  |  |  | 2 | area, arc, still, clouds 1, radius 34 |
| fpv | dive | PG-7VL shaped charge | main | 500 |  | spot | 0.92 | 1 | 62 | 64 | 5 / 10 / 15 |  | no limit | area, top, suicide, flat |
| ghoul | dive | PG-7VS rocket grenade | main | 480 |  | spot | 0.8 | 1 | 50 | 60 | 5 / 10 / 15 |  | no limit | area, top, suicide, flat |
| lancet | dive | 3 kg warhead | main | 600 |  | spot | 0.8 | 1 | 60 | 72 | 8 / 16 / 25 |  | no limit | area, top, suicide, flat |
| bradley | ap | 25 mm M919 armour-piercing dart | main | 600 |  | los | 0.72 | 4 | 13 | 28 |  |  | no limit |  |
| bradley | he | 25 mm M792 high-explosive | main | 600 |  | los | 0.74 | 4 | 8 | 7 | 1.5 / 3 / 6 |  | no limit | area |
| bradley | tow | BGM-71 TOW missile | main | 1050 | 65 | los | 0.86 | 1 | 74 | 86 | 3 / 6 / 10 |  | 2 | still, flat |
| bradley | coax | M240C 7.62 mm coaxial | bonus | 350 |  | los | 0.5 | 5 | 6 | 3 |  |  | no limit | mg |
| bradley | smoke | M257 smoke launchers | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| bmd4 | he100 | 2A70 100 mm high-explosive | main | 700 |  | los | 0.8 | 1 | 38 | 20 | 9 / 18 / 30 |  | no limit | area |
| bmd4 | ap | 2A72 30 mm armour-piercing | main | 550 |  | los | 0.7 | 3 | 18 | 26 |  |  | no limit |  |
| bmd4 | arkan | 9M117M1 Arkan missile | main | 1050 | 100 | los | 0.83 | 1 | 70 | 78 | 3 / 6 / 10 |  | 2 | flat |
| bmd4 | coax | PKT 7.62 mm coaxial | bonus | 350 |  | los | 0.5 | 5 | 6 | 3 |  |  | no limit | mg |
| bmd4 | smoke | 902V Tucha smoke | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| gepard | flak | Twin 35 mm Oerlikon, high-explosive | main | 650 |  | los | 0.8 | 5 | 9 | 9 |  |  | no limit | antiAir |
| gepard | ap | 35 mm armour-piercing | main | 600 |  | los | 0.72 | 3 | 17 | 30 |  |  | 1 |  |
| gepard | smoke | 76 mm smoke launchers | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| msta | he152 | 152 mm high-explosive | main | 1500 | 200 | spot | 0.45 | 1 | 72 | 46 | 14 / 29 / 48 | 28 | 3 | area, arc, still |
| msta | krasnopol | Krasnopol guided shell | main | 1500 | 200 | spot | 0.9 | 1 | 78 | 52 | 13 / 27 / 45 | 5 | 1 | area, arc, still, flat |
| msta | hmg | NSVT 12.7 mm roof gun | bonus | 420 |  | los | 0.45 | 3 | 14 | 11 |  |  | 6 | mg |
| msta | smoke | 902B Tucha smoke | bonus | 60 |  | any |  |  |  |  |  |  | 2 | area, clouds 3, radius 16, thrown 45 |
| stugna | stugna | Stugna-P RK-2S missile | main | 1100 | 100 | los | 0.87 | 1 | 74 | 90 | 3 / 6 / 10 |  | 3 | flat, quiet, setup 40 |
| stugna | stugnaHe | Stugna-P RK-2OF high-explosive | main | 1100 | 100 | los | 0.87 | 1 | 34 | 14 | 7 / 14 / 24 |  | 1 | area, flat, quiet, setup 40 |
| stugna | rifle | AK-74 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| kornet | kornet | 9M133 Kornet missile | main | 1150 | 100 | los | 0.88 | 1 | 78 | 98 | 3 / 6 / 10 |  | 3 | flat, setup 40 |
| kornet | kornetTb | Kornet thermobaric missile | main | 1150 | 100 | los | 0.88 | 1 | 36 | 14 | 8 / 16 / 26 |  | 1 | area, flat, setup 40 |
| kornet | rifle | AK-12 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| verba | verba | 9K333 Verba missile | main | 650 |  | los | 0.65 | 1 | 60 | 10 |  |  | 2 | flat, antiAir, airOnly |
| verba | rifle | AK-12 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| uaSquad | rifle | AK-74 rifles and PKM | main | 280 |  | los | 0.5 | 1.2 per man | 1 | 2 |  |  | no limit | mg |
| uaSquad | nlaw | NLAW anti-tank missile | main | 400 | 20 | los | 0.85 | 1 | 66 | 68 | 3 / 6 / 9 |  | 1 | top |
| uaSquad | frag | M67 fragmentation grenade | bonus | 35 |  | los | 0.8 | 1 | 4 | 3 | 5 / 10 / 15 | 4 | 3 | area, arc |
| uaSquad | smokeg | M18 smoke grenade | bonus | 35 |  | any |  |  |  |  |  |  | 2 | area, arc, clouds 1, radius 13 |
| ruSquad | rifle | AK-12 rifles and PKP | main | 280 |  | los | 0.5 | 1.2 per man | 1 | 2 |  |  | no limit | mg |
| ruSquad | rpg | RPG-7V2 with PG-7VR tandem rocket | main | 260 | 15 | los | 0.72 | 1 | 58 | 74 | 3 / 6 / 9 |  | 2 | area |
| ruSquad | frag | RGN fragmentation grenade | bonus | 35 |  | los | 0.8 | 1 | 4 | 3 | 4 / 9 / 14 | 4 | 3 | area, arc |
| ruSquad | smokeg | RDG-2 smoke grenade | bonus | 35 |  | any |  |  |  |  |  |  | 2 | area, arc, clouds 1, radius 13 |
| fpvTeam | rifle | AK-74 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| ghoulTeam | rifle | AK-12 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| lancetTeam | rifle | AK-12 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| lelekaTeam | rifle | AK-74 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
| zalaTeam | rifle | AK-12 rifles | bonus | 250 |  | los | 0.45 | 1 per man | 1 | 2 |  |  | no limit | mg |
<!-- end:weapons -->

`slot` is what the shot uses up: the action or the bonus action. `pen` is penetration, `blast` the lethal / severe / light radius. Flags: `area` may be aimed at the ground, `arc` lobbed, `top` strikes the roof, `still` cannot fire after moving, `suicide` one-way drone, `dart` kinetic, `flat` guided, `airburst` bursts overhead, `mg` machine gun or rifles.

A shot is refused, with nothing changed, if any of these fails: it is the unit's turn; its slot is unused; ammunition is left; a `still` weapon's unit has not moved; the target is within range + 0.5 m and not closer than `min`; a point is on the map and the weapon is `area`; a unit target is an enemy that the side sees; a drone target is shot at by an `mg` or a weapon that does not fire single shots, and never by `arc` or `suicide`; for need `los`, the line is clear. Smoke may also be aimed at one's own units. A drone is only within range up to 200 m, unless the weapon is `antiAir`. A one-way drone's strike has its own range; the distance flown before does not shorten it.

Firing uses the slot and one round of ammunition, makes the unit loud, and turns its turret.

### Chance to hit

```
falloff = flat ? 0 : 0.45 (distance / range)^1.6
hands   = 1 + 0.05 * skill + (trait aim: 0.1) - (relief: 0.2)
chance  = acc * hands * (1 - falloff) * (1 - cover * (flat ? 0.4 : 1))
target is a drone:                              * (antiAir ? 0.7 : 0.15)
unguided artillery corrected by a spotter drone: * 1.4
drone dive: for each air defence unit that covers the target: * 0.7
one shot without a blast at a squad:            * 0.5
drone dive: for each other enemy ground unit with an mg within 130 m of the target: * 0.96
limited to 0.05 .. 0.95, against a drone 0.02 .. 0.95
```

A shot at the ground always "hits". The chance is worked out once per order.

### Cover

| Target | Where | Cover |
| --- | --- | --- |
| soldier | trench | 0.6 (0.3 against airburst) |
| soldier | woods | 0.4 |
| soldier | within 4 m of a wall, 3 m of an object, or in a crater | 0.35 |
| vehicle | woods | 0.2 |

Drones never have cover. For the chance to hit a squad, cover is the average over the men in view (`los` weapons) or over all standing men (the others).

### Armour

`top` and `arc` weapons hit the roof. For others, take the angle between the target's hull and the bearing to the firing unit: under 0.9 front, under 2.3 side, else rear.

```
bite = pen <= 0.7 armour ? 0.04 : clamp(0.35 + (pen - armour) / 60, 0.1, 1)
hull damage = dmg * bite * (dart and armour < 20 ? 0.7 : 1)
```

A bite below 0.06 is reported as "Bounced".

### One order, round by round

The number of rounds is `shots`, or `round(perMan * soldiers with a clear line to the target)`. A one-way drone is removed before its round. Rounds stop when a target unit is destroyed.

**A round without a blast at a squad.** Draw for the hit (`random < chance`), then for which soldier among those the firing unit has a clear line to; the others cannot be hit, and the burst stops when none is left in view. On a miss, draw twice for where it lands. On a hit, the soldier takes `70 + 70 random`.

**Any other round.**

1. Draw for the hit.
2. If it missed, or a weapon with `scatter` is aimed at the ground, it lands off the mark by `(scatter or 9) * share` metres, at angle `7 random` from +x towards +z. The share is `0.3` for a `flat` weapon that hit, else `0.35 + 0.65 random` (drawn before the angle).
3. A diving drone that missed is shot down on the way if `random < 0.25`. The order ends there.
4. If it hit a vehicle or drone, that takes `hull damage * spread`.
5. A weapon with a blast explodes where it landed.

### Blast

Strength at distance d for rings a / b / c:

```
d <= a: 1      d <= b: 1 - 0.55 (d - a) / (b - a)      d <= c: 0.45 - 0.37 (d - b) / (c - b)      beyond: 0
```

If a building lies between the blast and what it reaches (sampled in equal steps of at most 3 m, ends not included), multiply by 0.15. Each soldier's own cover counts: his damage is multiplied by `1 - 0.85 cover`. Units further than c + 20 m are ignored, and drones are only hurt by airbursts. Own units are hurt like any other. Units are worked through in the order of the unit list.

- Each soldier takes `100 * strength * wall * (1 - 0.85 cover)`, measured from where he stands. 99 or more kills. More than 1 is multiplied by `spread` (one draw per soldier). 1 or less does nothing.
- A vehicle takes `3.2 a * strength * wall * bite(pen = 1.6 a, roof armour)`, with d measured from its middle less 0.6 of its size, and not below 0. There is no draw, and less than 1 does nothing.

A direct hit on a vehicle does its hull damage and then the blast as well.

### Smoke

A cloud lasts for the rest of the round and all of the next. Launchers lay their clouds in a fan at a fixed distance towards the aim point, 0.55 rad apart. Other smoke lands exactly where it is aimed.

## State and orders

The battle state is plain data and can be saved as JSON. Its fields are listed at the top of `turns.js`. Orders are functions that return a list of events for the interface, or null with nothing changed if the order is not allowed: `doMove(state, unit, x, z, shape?)`, `doForm(state, unit, shape, face?)`, `doBoard(state, unit, carrier)`, `doUnload(state, carrier, point)`, `doFire(state, unit, weapon, target)`. `endSide(state)` ends a group's turn; it returns `[{ t: 'round' }]` when a new round began and an empty list otherwise.

| Event | Fields |
| --- | --- |
| `move` | `id`, `pts` path as [x, z] points |
| `say` | `text`, and `id` or `x`, `z` |
| `shot` | `id`, `k` unit kind, `w` weapon id, `icon`, `from`, `x`, `z` where it landed, `hit`, `by` number of the soldier who fires, `up` at a drone, `quick` (burst), `arc`, `suicide`, `shotDown` |
| `smoke` | `id`, `from`, `x`, `z`, `r`, `arc` |
| `blast` | `x`, `z`, `r` rings, `air` |
| `hurt` | `id`, `n`, `x`, `z` |
| `down` | `id`, `man`, `n` his name |
| `dead` | `id`, `k`, `side`, `x`, `z`, `adrift` a drone whose pilots fell |
| `crew` | `x`, `z`, `side`, `out` names of those who got out, `lost` the others |
| `launch`, `recall` | `id` of the drone, `team` |
| `form` | `id` |
| `board` | `id`, `carrier` |
| `unload` | `id`, `carrier`, `x`, `z` |
| `bail` | `id`, `x`, `z`, `side`, `n` men who got out |
| `round` | none |

### Replays

Every accepted order is added to `state.orders`:

```
{ do: 'setup' }   { do: 'place', unit, x, z }   { do: 'begin' }      before the first round
{ do: 'launch', unit: team }   { do: 'recall', unit: drone }
{ do: 'form', unit, shape, face? }
{ do: 'board', unit, carrier }
{ do: 'unload', unit: carrier, x, z }
{ do: 'move', unit, x, z, shape? }    { do: 'fire', unit, weapon, target }    { do: 'fire', unit, weapon, x, z }    { do: 'end' }
```

`replay(faction, seed, orders, size, plan, map)` plays a battle again and gives an identical state. Another engine's sines and powers may differ in the last digits, so compare positions and damage with a small tolerance. A difference that small can in rare cases still change a sight line or a hit; the first order where the two states differ shows which rule to look at.

## Campaign

`campaign.js` links eight battles (`MISSIONS`) for Ukraine as side 0. The army of at most 12 units is carried from each to the next.

- **A battle** is started with `newBattle('UA', seed, 'full', plan)`. The plan gives both forces and the goal. `state.goal` is the place to hold: `win` holds the rounds that each side needs alone there (0: it cannot win that way), `limit` the last round, `holder` the side that wins when time runs out. Without a holder the longer hold wins.
- **Afterwards** (`settle`) damage, fallen soldiers and experience come home, also from squads inside vehicles. A destroyed unit is gone. Kinds with `inf` can be recruited again at any time, with new people; every other kind is issued once in a campaign.
- **People**: the dead go on the wall (`campaign.wall`) and their names never come back. A crew that got out of a destroyed vehicle waits in `campaign.crews`; the most experienced one takes the next vehicle that is recruited, with half its experience times the share of seats it fills. New people take the empty seats.
- **Drones**: used ones are replaced as part of a repair, two FPV or one Leleka for a point. One that is in the air when a battle ends comes home.
- **Viktor Sorokin** commands the enemy's first T-90 in every battle until he is killed.
- **Points** for a win: 11 + 3 per battle already won, for a loss: 7. On top comes a quarter of the price of each enemy destroyed. A full repair costs half the price of the unit, in proportion to the damage. An army with nobody left on the ground has at least 8 points.
- **Experience**: 1 for coming home, 1 for a win, 2 for each unit destroyed. Ranks at 4, 9 and 16. Each rank adds 1 to initiative and 5% to the chance to hit.
- **Losing** repeats the battle; two losses in a row end the campaign. `{ do: 'retreat' }` loses at once and saves what is left.

`node tests/campaign.js 40` plays whole campaigns, computer against computer, and prints how hard each battle is.

## The computer

The computer gives the same orders as a player and draws no dice, so its orders replay like anyone else's. It is not part of the rules, and another version may use a different one. How this one decides is described in `ai.js`. It uses only what its side sees, with one exception: a Lancet flies towards a howitzer that has just fired, even if nobody sees it.
