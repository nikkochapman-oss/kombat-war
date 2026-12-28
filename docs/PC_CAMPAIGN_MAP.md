# The campaign on the district map

The rules without pictures. They replace the eight battles of `PC_CAMPAIGN.md`. Code: `pc/KombatWar/Source/KombatRules`, folders `District`, namespace `kombat::district`. Start with `Campaign.h`.

One district, one company, days that pass. Each day the player looks at what he believes, places his people, fights at most one battle, and lives with it. The enemy does the same on the same map. The front can be held or lost. The war is never won.

## The objects

| Object | What it is |
| --- | --- |
| Place | One of 16 invented places, named as in `pc/words`, with a holder, a use and a battlefield. Repair yard, hospital, drone workshop, rail stop, crossroads and high ground each give something |
| Road | Joins two places. A place is **supplied** if own ground connects it to brigade's depot, or the enemy's to his railhead. Anything else is a **pocket**: no supplies, and heart and strength sink, on both sides |
| Person | Who he is, what he can do, how he feels, and where he is: ready, in hospital, missing, captured, gone home, dead and so on |
| Team | Three of them, up to six people each. One thing a day: march, fight, rest, scout or dig in. The commander travels with one and leads all |
| Force | What the enemy really has at a place. Whoever attacks comes from there, and whoever falls is missing there |
| Operation | A fight on offer: assault, hold, raid, snatch, reconnaissance, kill or capture, break out, rescue |

## What he knows and what is true

`Campaign` has two halves. The **picture** is everything the player may see. The **truth** holds the enemy's forces and plans, tomorrow's weather, hidden traits, the fate of those left behind, and the dice. Decisions are checked against the picture alone, so a refusal gives nothing away. Numbers about people and brigade are for the rules: `Telling.h` turns them into words, and a view shows nothing else. A view that takes only the picture cannot leak, and the simulated players get no more either.

A **report** has a day, a source and a rough strength, and can be old or wrong. A **warning** of an attack starts as "something in the north" and sharpens with every source. There is no clock, only "soon" or "in a few days", and that can be wrong too. The enemy does not know where our teams are. He goes by what ground is worth and by his own strength.

## A day

1. **Dawn.** Today's weather is known, tomorrow's is a forecast. Reports come in. If he attacks today, that is known now. At least three operations are on offer, one of them a cheap look at the place we know least about.
2. **The player decides**: teams, duties, promotions, leave, a memorial, requests, prisoners, new people, headquarters. All of it is in `Decisions.h`.
3. **One battle**, or none. An attack he does not answer is settled without him: brigade's soldiers hold or lose the place, and a team of ours there falls back.
4. **Night.** People heal and tire, brigade delivers or does not, the enemy brings up troops, digs and plans.

## The rules that matter

- **The first morning** is played by four people. Survivors come east with experience and trust. The sergeant becomes the commander, and only now gets traits: one is free, the second costs one point of flaws, the third two more. If he fell, the next survivor takes his place. What he is best at counts in every battle he goes to.
- **New people.** We meet some and the player says yes or no. If somebody is lost and nobody has been found, brigade sends a man he cannot choose, whose traits nobody knows. The others do not take to him at first if he comes in a dead man's place. A few fights together change that. Who asks brigade for people gets three at once, if there is room for them, and there are never fewer than six who can fight.
- **Trust** is one value for each pair. Fights side by side, rescues and cover raise it. Near misses and being left behind lower it. The battle hears "trusts" or "does not get on", the player only words. The one who trusted a dead man most keeps something of his, if he was brought out.
- **Learning.** People become what they are used for, but not after one day in another job. Somebody under 25 learns faster in his first six battles: a little if he is worn out, more if he is rested and in good heart, and most if somebody who leads well takes him along as well. So he may become one of the best, or not. He takes after the experienced one he trusts most, good and bad, as far as that is habit and not nature, and may keep a flaw from a day that was too much.
- **Wounds and morale.** Serious wounds take days, longer without the hospital. Very low morale, and somebody refuses a risky operation. Rest, leave, a memorial and kept promises help.
- **An enemy who is left alone.** Where we could strike and have not for four days, more of his troops arrive, they get better, and his guns and drones wear down brigade's soldiers and trenches opposite, a few every night. A raid or even a look puts a stop to it for a while. What we leave alone also joins his attacks with its drones and vehicles, and makes the last one bigger. So sitting still has its price.
- **What a raid is worth.** It takes his guns, his drones or his vehicles there, puts off an attack from there, and makes him wary: for five days half of his soldiers there stay at home, and are missing in his attacks, the last one too. A snatch and the hunt for an important man make him wary as well. Without that man his people there and next to it fight less well.
- **Digging.** Scrapes, a trench, then dugouts grow with days and people, on both sides, and are the starting positions in battle.
- **Headquarters** lies in one of the places. If it is lost or cut off, headquarters moves and stores stay behind. Moving in time costs less.
- **Brigade** is asked for a capability and sends what is on the shelf, sooner if crossroads and rail stop are ours. It can hold a place that has a way to it. Guns behind the map are granted for one operation, as a few calls.
- **Orders.** Brigade may want a place held at any cost, or for a time and then left. The player can do otherwise. Leaving is judged by losses, the enemy's strength, what was done, and whether the place was cut off. Without a reason it means deaf ears for a while and an enemy who pushes on. Winning where the place was written off is remembered.
- **Neighbours.** A call for help that could not be answered never counts against him.
- **Prisoners.** The commander sits down with him first, and one more of ours can try if he gets nowhere. After a failure the player reads what sort of man the prisoner seems to be, which helps to choose the second one. That he lies, the player is never told: a liar seems tired. Calm suits the frightened, a hothead makes an officer shut up for good but can get something out of a silent man. Everyone handed over counts towards an exchange, whether he talks or not. A conscript knows nothing of the district, a specialist his trade, an officer the plan or where another one sleeps. Some lie.
- **Radio.** A good operator, one with a clear voice or some experience, gets a request here a day sooner. Without one everything takes a day longer.
- **A team in a pocket** gets a little ammunition by drone at night, if the drones get through. In bad weather most do not. It fights with that and nothing else, and does not lose heart as fast.
- **Team traits** are earned by the whole team, go into the battle and have an effect here as well: four nights in a row, or one perfect one, and it owns the night (which tires it less). Three times unseen: ghosts (their watch is always right). The same place held twice: bridge holders (dig twice as fast). Six drones down: drone hunters (his drones do not wear down the place where they stand). Three fights with wounded and nobody left behind: losses hit them less, until somebody is left behind. Three fights tired from the start: worn thin, until they have really rested.
- **The one who commands over there** turns up on our radio three times, once in each phase. By then he has learned what we did most in it: come at night, raid, storm or sit and wait. He is ready for just that until the next time, and says so. Whoever changes his ways surprises him again.
- **The reporter** turns up now and then and stays a few days. She may come along on one operation: at the back there is no story, at the front she can be hit. A clean win brings praise and equipment, proper drones for those who fly home-made ones. A brutal fight brings gifts out of sympathy. If she is hurt, our name suffers badly. The end knows whether anybody wrote about us.
- **Left behind** means missing. Only the truth knows whether he is dead or a prisoner. Brigade may find out, and may get him back.

## Three phases and one last operation

Armour in 2022, drones over everything in 2023, small groups in the war as it is now. A few fights for ground end a phase, whoever wins them, or else time does. Months pass in between.

The plan wants 12 to 15 operations, a short and loud opening, and most of the game in the war as it is now. So a phase ends after 3, 2 and 5 fights for ground, or at the latest after 4, 3 and 6 days, and the last operation waits one to three days more. Each phase begins with an attack of his being prepared.

Then comes one last big operation: an assault on the best place he has left if we hold much, a stand at the best place we have left if we do not. If it goes well, this part of the front holds. If not, it is a fighting retreat. The war goes on either way. The **epilogue** is facts for others to put into words: the front, the places, brigade's opinion, what the team is known for, friends, mementoes, the first people, and the dead in the order they fell. Nothing else ends a campaign.

## Where it meets the battle

`BattleContract.h` is the only place: a `BattleOrder` goes in, a `BattleResult` comes out. `CommanderPlan` and the result of the first morning start a campaign, `Save.h` keeps it, and also writes an order or a result as text for another program.

`Battles.h` makes a battle from an order (`battleFor`) and a result from its end (`resultOf`). `BattlePlan.cpp` says who is there and what he does, `Battlefield.cpp` where, `BattleReport.cpp` what came of it.

| Operation | The battle | Won when |
| --- | --- | --- |
| Assault | Five are at their posts, the others rest behind them and come from round 5 on. Four to six soldiers of brigade come along, from the place where we set out if there are that many | We stand in the middle alone for three rounds, or enough of them are down. Conscripts give a place up after half, veterans after four fifths |
| Hold | Waves, the worst first: a column in 2022, a probe and an assault behind it in 2023, small groups that slip past now | Enough of them are down. If brigade wants the place held for a time, we may go after eight rounds |
| Raid | Two or three guards who expect nobody, round his guns, or else his pilots, or a carrier. The others come from round 13 on | It is destroyed. Then everybody has to get out |
| A look | The same guards | Somebody has had the middle in sight for two rounds, and they are out |
| Kill or capture | The same, round the bed of the important man, or an empty one if the tip was wrong | He is dead, and they are out |
| Rescue | Everybody of ours who is missing there, or a pilot of brigade's, lies halfway between us and them | At least one has been carried out, or nobody is left to keep us from them. Whoever stays there can be fetched the next time |
| Snatch, break out | No battle yet, on paper only | |

- **The ground.** Every place has a piece of 310 by 385 m of one of the five maps for itself, in `Places.cpp`. We always come from the lower end. No two places that are joined by a road share any of it.
- **A fair start.** We start in a place that nobody of theirs can see. The first wave comes at the far edge, his drones not before the second round. Tests make sure for every place and kind that nobody is seen before his first turn and that a round of waiting costs nobody.
- **From the campaign:** job, rank, traits, tiredness, spirits, who trusts whom and who does not get on, who has learned to drive, what the commander is best at, team traits, the store, guns that were promised, a vehicle, brigade's soldiers, what has been dug, night, and whether he is ready for us (guards awake, help sooner). Weather and mud go in as they are, and `Weather.h` says what they do.
- **A vehicle to take.** Where only a few of his guards are awake, the first of his vehicles stands empty behind them (`Plan::parked`). It is ours if somebody drives it off the map.
- **Back to the campaign:** besides people and losses, the prisoners that ours have for certain, the vehicles that they have taken, and who covered whom or nearly hit him.
- **When it is over.** A task that is done counts, also when time runs out before everybody is home. Whoever was treated comes home if anybody of ours gets away.
- **In the middle of it.** A battle that has begun has to be fought to its end. The campaign page keeps every line that changed it and plays them again when the player comes back.
- **How many come.** Not all of a big attack comes to where we are: 16, 10 or 8 soldiers by phase, and a sixth of what is beyond that. For the last operation brigade sends seven soldiers more than there are.

What the battle cannot do yet, so that nothing is made up:

- Nobody gives up by himself yet, so battles bring no prisoners, and the important man is killed or gets away. As soon as somebody does, he can be taken and brought home.
- The page has no buttons yet for prisoners and for getting into a vehicle.
- His guns do not fire. Neighbours with a task of their own are not there, and nobody calls for help, so the page does not speak of them.
- The vehicle has a crew of brigade's, led by the computer. Ours do not sit in it.
- Leadership counts through rank and traits only.
- There is no Javelin: one from the store is an NLAW. Home-made drones fly like the others with a radio.
- Traits that are shown, earned or lost: the battle does not tell.
- The dead cannot be carried. They are brought home if the field is ours in the end.

## Last simulation

27 December 2026, on paper with `kombat-district 400` and with every battle fought by the computer with `kombat-district 100 real`. The computer leads our people less well than a careful person would.

| Player | Front holds, on paper | Front holds, fought | Days | Battles | Won, fought | Places held of 16 | Dead |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Careful | 36% | 52% | 15 | 12 | 78% | 9.8 | 11 |
| Greedy | 45% | 55% | 13 | 13 | 56% | 12.4 | 21 |
| Raider | 30% | 26% | 16 | 13 | 75% | 7.2 | 12 |
| Passive | 24% | 19% | 16 | 2 | 39% | 7.5 | 6 |
| Random | 1% | 1% | 16 | 4 | 55% | 7.1 | 2 |

Nobody got stuck, and no morning had fewer than three operations. No ending was commoner than 5% with Careful and 13% with Greedy, of 400 each. Raider never takes ground, so his campaign always ends with a stand, but against a weaker attack than the one Passive has to face.

### Where the losses come from

28 December 2026, 60 campaigns each, all battles fought by the computer. "Ours" are the named people of the company, and nobody else.

| Player | Ours dead at the end | Missing or prisoners | Crippled | Brigade's soldiers lost, of those who came along |
| --- | --- | --- | --- | --- |
| Careful | 10.7 | 2.4 | 0.8 | 9 of 25 |
| Greedy | 20.2 | 7.7 | 1.2 | 25 of 44 |

- **A few battles do it.** In more than half of the careful player's battles nobody is lost for good. Two of his twelve cost three people or more, and seven tenths of all losses.
- **Half of the dead die at once**, the other half bleed to death. A computer player who runs to everybody who is down saves nobody on balance: more helpers fall, and more are left behind.
- **Fewer enemies hardly help.** With a quarter fewer the careful player still loses 10.1.
- **How the battle is led matters most.** If our people stop 100 m away, lie down and fire while brigade's soldiers go in, the careful player loses 7.5 and the greedy one 8.7. Brigade then loses 15 and 34.
- **Milder wounds.** Half as many deadly hits on ours, and two rounds more until somebody bleeds to death, bring the careful player to 7.9 and the greedy one to 16.5.

So nearly every team is known for what it has cost them, and brigade writes off a quarter of the careful ones. None of this has been changed yet.

### The battles

`kombat-battles 200`: the share that the computer wins, fought and on paper, with orders from simulated campaigns. None was stuck. A place is weak, usual or strong as a report would call it.

| Operation | Weak | Usual | Strong | Rounds |
| --- | --- | --- | --- | --- |
| Assault | 82%, paper 88% | 79%, paper 61% | 52%, paper 47% | 7 to 9 |
| Hold | only 3 of them | 79%, paper 73% (66 battles) | 44%, paper 36% | 9 to 14 |
| Raid | 74%, paper 76% | 84%, paper 77% | 69%, paper 82% | 12 to 13 |
| A look | 68%, paper 93% (28 battles) | 95%, paper 86% | 96%, paper 86% | 10 to 14 |
| Rescue | 78%, paper 86% | 90%, paper 84% | 91%, paper 89% | 12 to 13 |

Kill or capture is won in about one of ten, fought and on paper, because the man is seldom there. When he is, the computer gets him in six of ten.
