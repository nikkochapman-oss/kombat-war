# Tests of the C++ rules

They compile the rules of the PC version (`pc/KombatWar/Source/KombatRules`) without Unreal and check them against the JavaScript in `bf/`.

- **Unit tests**, taken from `tests/core`.
- **The campaign** exists only in C++ and has unit tests of its own (`CampaignTests.cpp`, `UpgradeTests.cpp`). The new one on the district map has `PlacesTests.cpp`, `ClimateTests.cpp`, `PeopleTests.cpp`, `CompanyTests.cpp`, `OperationTests.cpp`, `IntelligenceTests.cpp`, `BrigadeTests.cpp`, `RivalTests.cpp`, `ReporterTests.cpp`, `TeamTraitTests.cpp`, `TellingTests.cpp` and `CourseTests.cpp`, with battles fought on paper (`PaperBattle.cpp`), and `BattlefieldTests.cpp`, `RealBattleTests.cpp` and `ErrandTests.cpp` for real ones. So do reaction fire, armour and wounds (`ReactionTests.cpp`, `ProtectionTests.cpp`, `DamageTests.cpp`), the weather, prisoners, parked vehicles, the scripted hit and pairs (`WeatherTests.cpp`, `PrisonerTests.cpp`, `ParkedVehicleTests.cpp`, `ScriptedHitTests.cpp`, `PairTests.cpp`, and in `SurrenderTests.cpp` who gives up).
- **Recorded battles.** JavaScript plays battles and writes down the whole state after every order. C++ plays each of them twice: once order by order, and once with its own computer player, which must choose the same orders. Whole numbers and the dice must be equal, distances and the like within a millionth. The last line of the output counts numbers that differ at all. It should say 0.

## After a change in `bf/`

From the top folder of the repository:

```
node tools/export-rules.js                      numbers, names and maps for C++
node tools/record-battles.js                    the small set in pc/tests/records, kept in Git
node tools/record-battles.js build/records all  40 battles, about two minutes, not kept
```

A change of numbers, names or maps needs no more than that. A changed rule must be ported by hand: the first difference that the tests report shows which one.

## Linux

```
cmake -S pc/tests -B build/pc-tests
cmake --build build/pc-tests -j2
build/pc-tests/kombat-tests                     unit tests and the small set
build/pc-tests/kombat-tests build/records       unit tests and the large set
```

Add `-DCMAKE_CXX_COMPILER=clang++` for the other compiler, and `-DSANITIZE=ON` to look for memory errors.

## How hard is the campaign?

```
build/pc-tests/kombat-campaigns 60              60 campaigns with each commander, about 80 seconds on two cores
```

The computer plays both sides. It prints how often each commander wins, and how each battle goes. The goals are in `docs/PC_CAMPAIGN.md`.

## How hard are the test missions?

```
build/pc-tests/kombat-missions 200              200 battles of each mission, a few seconds
build/pc-tests/kombat-missions 200 raid         only one of them: hold, assault, raid, contact, drones or morning
build/pc-tests/kombat-missions 200 all fog      in this weather: clear, fog, rainAndWind, snow or heat
```

The player's side is led by different people (`Players.h`): an able one, whose share of victories is a lower bound for a careful person, a passive one who only ends his turns, one who listens for drones and hides from them (only in `drones`), one who waits nine rounds before he attacks (only in `assault`), and a clumsy one who walks everybody towards the goal together. The last numbers in a line are how many of the group have fallen by the end of each of the first six rounds. In the first round it should be nobody for the passive player and less than one for the clumsy one, or the mission starts unfairly.

## Does the district campaign work?

```
build/pc-tests/kombat-district 400              400 campaigns with each of five simple players, about 10 seconds
```

It shows how campaigns end, how much they differ, what becomes of the people, and whether anybody ever gets stuck. The battles are fought on paper. With `real` behind the number the computer fights every one that has rules already, and a campaign takes seconds. The last run is in `docs/PC_CAMPAIGN_MAP.md`.

## How hard are the operations of the campaign?

```
build/pc-tests/kombat-battles 200               200 battles of each kind, at weak, usual and strong places
build/pc-tests/kombat-battles 200 raid          only one kind
```

The orders come from simulated campaigns, so people, stores and enemies are what a player really has. The line under each row is the same on paper. `PaperBattle.cpp` takes its numbers from here: when the rules of the battle change, measure again and set them again.

## Windows, Visual Studio 2022 or 2026

Install the workload "Desktop development with C++", which brings CMake. Open the folder `pc/tests` with File > Open > Folder, choose `kombat-tests.exe` as the startup item and run it. Or in the Developer PowerShell:

```
cmake -S pc/tests -B build/pc-tests
cmake --build build/pc-tests --config Release
build\pc-tests\Release\kombat-tests.exe
```

## Reading a failure

```
FAILED: town-UA-full-hand-127.txt, played by the C++ computer: line 1927 (ai), event
    JavaScript: move 13 ~417.5 ~392.5 ...
    C++:        move 13 ~417.5 ~392.5 ...
```

The line number is that of the step in the record. The top of `tools/record-battles.js` explains the format.
