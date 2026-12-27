# The campaign on the district map

The rules without pictures. They replace the eight battles of `PC_CAMPAIGN.md`. Code: `pc/KombatWar/Source/KombatRules`, folder `Kombat/District`.

## The idea

One district, one company, days that pass. Each day the player looks at what he believes, places his people, fights at most one battle, and lives with it. The enemy does the same on the same map. The front can be held or lost. The war is never won.

## The objects

| Object | What it is |
| --- | --- |
| Place | One of 16 invented places. It has a holder, a use (hospital, repair yard, drone workshop, rail stop, crossroads, high ground) and a map to fight on |
| Road | Joins two places. A place is **supplied** if own ground connects it to the side's source: brigade's depot for us, the railhead for him. Anything else is a **pocket** |
| Person | Name, trade, home, speciality, traits, experience, grade, morale, tiredness, and where he is now: ready, in hospital, on leave, missing, captured, gone home, transferred or dead |
| Team | Three of them, up to six people each. A team stands at one place and does one thing a day. The commander travels with one and leads all |
| Force | What the enemy really has at a place: soldiers, skill, vehicles, drones, guns, how well dug in |
| Report | What the player was told about a force: day, source, a rough strength. Can be old or wrong |
| Warning | What he was told about an attack to come. It starts as "something in the north" and sharpens with every source that finds out more |
| Brigade | Its opinion of us (standing), requests on their way, and the allied soldiers it has put into places |
| Operation | A fight on offer: assault, hold, raid, snatch, reconnaissance, kill or capture, break out or rescue. Some have a neighbour nearby with a task of his own |

## What he knows and what is true

`DistrictCampaign` has two halves. The **picture** is everything the player may see. The **truth** holds the enemy's forces and plans, tomorrow's weather and the dice. Decisions are checked against the picture alone, so a refusal gives nothing away, and a view that only takes the picture cannot leak anything. The simulated players get no more than that either.

There is no clock. The player hears "soon" or "in a few days", and that can be wrong as well. The enemy keeps the same rule: he picks his target by what it is worth and what he can see himself, not by where our teams are.

## A day

1. **Dawn.** The weather is known, tomorrow's is a forecast. Reports and warnings come in. If he attacks today, that is known now. Two or three operations are on offer, one of them always cheap.
2. **The player decides**: move teams, let them rest, scout or dig in, change who is in them, promote, send on leave, hold a memorial, ask brigade for something.
3. **One battle**, or none. He picks the operation, the team, day or night, and who stays behind. An attack he does not answer is settled without him: allied soldiers hold or lose the place, and a team of ours there falls back.
4. **Night.** People heal and tire, brigade delivers or does not, the enemy digs in, brings up troops, moves them to where nobody has been looking, and plans.

## Rules that matter

- **The first morning** is played before the campaign with four people, the player's own man a sergeant among them. The survivors come east as the core of the company, with more experience than those who join there, and what became of the man who briefed them is remembered. Only then does the player make the sergeant his commander: one trait is free, the second needs one point of flaws, the third two more. If the sergeant fell, the next survivor takes his place.
- **New people.** We meet some on operations and on the map, and the player says yes or no. A gap he does not fill himself is filled by brigade with somebody he cannot choose, whom nobody knows. Of people met he knows one trait, of a replacement none. The rest shows in battle.
- **Trust** is one value for each pair. Fights side by side, rescues and cover raise it. Near misses and being left behind lower it. The battle hears only "trusts" or "does not get on", the player only words. When somebody dies and was brought out, the one who trusted him most keeps something of his.
- **Learning.** Everybody learns and becomes what he is used for. Somebody under 25 learns much faster in his first six battles if he is rested and in good heart, takes after the experienced one he trusts most, good and bad, and may keep a flaw from a day that was too much for him.
- **Weather** hits both sides the same and goes into the battle. Fog and wind keep drones down, so there are fewer reports as well. Rain leaves mud. "Fog tomorrow" is a reason to wait, if the forecast is right.
- **Pockets** get no supplies and lose heart. The enemy's do too, so cutting him off is a way to win a strong place.
- **Wounds.** Light ones heal at once, serious ones take days in hospital, crippled people go home. If the hospital is lost, healing takes longer and some never come back.
- **Morale** sinks with losses, no rest and pockets. Very low, and somebody refuses a risky operation. Leave, rest, a memorial and kept promises lift it.
- **Brigade** is asked for a capability, never for a model. It sends what is on the shelf, sooner if the crossroads and the rail stop are ours. It can be asked to hold a place, and comes only where there is a way. It can also be asked for guns behind the map, 82 mm mortars or artillery, and grants a few calls for the next operation or none. The 60 mm mortar is our own, and its rounds have to be supplied.
- **Digging.** Scrapes, a trench and at last dugouts with a roof grow with the days and with the people who hold a place, on both sides. They are the starting positions in the battle.
- **Headquarters** lies in one of the places. If that is lost or cut off, it has to move, and stores stay behind. Moving in time costs less.
- **Brigade's orders** for a place under attack: hold at any cost, or hold for a time and then leave. The player can always do otherwise. Brigade asks whether it made sense: how many were down, how many of him there were, whether the task was as good as done. Leaving without a reason means deaf ears for a while and an enemy who pushes on. Staying and winning where the place was written off is remembered as well.
- **His numbers are real.** Whoever attacks comes from a place on the map, and whoever falls is missing there.
- **Prisoners** we bring out can be handed to brigade at no cost. Every one of them counts towards an exchange, whether he talks or not. What he says is a separate gain: a conscript knows nothing about the district, an officer may know the plan, a specialist knows his own trade, and some lie.
- **Kill or capture.** Somebody names an important man and a place, and it can be old or wrong, so the bed may be empty. Alive he is worth most, and what he says can lead to the next one.
- **Vehicles.** One of ours can come along on an operation. A vehicle taken from the enemy comes home and is ours, as worn as it is.
- **Left behind.** Whoever is left on the field is missing. Only the truth knows whether he is dead or a prisoner, and brigade may find out in time. It can get a prisoner back in an exchange, and those we handed over help.
- **Neighbours.** Brigade judges only what the player chose. A call for help that could not be answered never counts against him.

## Three phases and one last operation

Armour in 2022, drones over everything in 2023, small groups in the war as it is now. A few decisive fights end a phase, whoever wins them, and months pass before the next. Because the enemy attacks by himself, waiting ends a phase too.

At the end of the third phase comes one last big operation. Where and what it is depends on how the campaign stands: an assault on the best place he has left, if we hold much of the district, or a stand at the best place we have left. If it goes well, this part of the front holds. If not, it is a fighting retreat. The war goes on either way.

The **epilogue** is facts, not text: how the front ended, which places are held, what brigade thinks, what the team is known for, who became friends, a line for each of the first people, and the names of the dead with day and place. A lost battle never ends the campaign early, and one cheap operation and fresh recruits are always there.

## Where it meets the battle

`BattleContract.h` is the only place. **In:** operation, map, phase, day or night, weather, mud, the people who go, stores, fire support, a vehicle, brigade's order, what has been dug on both sides, the enemy's force, allied soldiers, the neighbour, the dice. **Out:** was the aim reached or was it broken off, how each person fared and who saved whom, what the enemy lost, what was used up, the prisoners with rank, role and nature, and for each call for help whether it could be answered and whether it was.
