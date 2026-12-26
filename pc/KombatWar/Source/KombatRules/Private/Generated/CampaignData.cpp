// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.

#include "Kombat/Campaign.h"
#include "../Tables.h"

namespace kombat {
namespace {

constexpr KindId enemy1[] = {KindId::Btr, KindId::RuSquad, KindId::RuSquad};
constexpr KindId enemy2[] = {KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::GhoulTeam};
constexpr KindId enemy3[] = {KindId::Bmd4, KindId::RuSquad, KindId::RuSquad, KindId::Kornet, KindId::GhoulTeam};
constexpr KindId enemy4[] = {KindId::T90, KindId::Btr, KindId::Bmd4, KindId::RuSquad, KindId::RuSquad, KindId::GhoulTeam, KindId::LancetTeam, KindId::ZalaTeam};
constexpr KindId enemy5[] = {KindId::T90, KindId::Bmd4, KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::Msta, KindId::GhoulTeam, KindId::ZalaTeam};
constexpr KindId enemy6[] = {KindId::Bmd4, KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::Kornet, KindId::Verba, KindId::Msta, KindId::LancetTeam};
constexpr KindId enemy7[] = {KindId::T90, KindId::T90, KindId::Bmd4, KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::RuSquad, KindId::Msta, KindId::GhoulTeam, KindId::LancetTeam, KindId::ZalaTeam};
constexpr KindId enemy8[] = {KindId::T90, KindId::Bmd4, KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::Kornet, KindId::Verba, KindId::Msta, KindId::LancetTeam, KindId::ZalaTeam};
constexpr Mission ALL_MISSIONS[] = {
    {.map = MapId::River, .name = "First contact", .text = "A Russian patrol is feeling its way towards a farm on our side of the river. Keep them out of it.", .goalName = "the farm", .x = 340, .z = 1000, .r = 80, .win = {0, 2}, .limit = 11, .holder = 0, .skill = 0, .enemy = enemy1},
    {.map = MapId::River, .name = "The west bridge", .text = "The patrol came over the western bridge. Take it before they bring more across.", .goalName = "the west bridge", .x = 190, .z = 528.6507720487214, .r = 75, .win = {3, 5}, .limit = 18, .skill = 0, .enemy = enemy2},
    {.map = MapId::Treelines, .name = "Trench line", .text = "They have dug in among the tree lines. Break into their trench and hold it. They will not leave by themselves.", .goalName = "the trench", .x = 528, .z = 576, .r = 75, .win = {2, 0}, .limit = 18, .holder = 1, .skill = 0, .enemy = enemy3},
    {.map = MapId::Village, .name = "The village", .text = "Tanks are reported for the first time. They are coming down the village street. Hold the square until relief arrives.", .goalName = "the village square", .x = 500, .z = 700, .r = 75, .win = {0, 2}, .limit = 15, .holder = 0, .skill = 0, .enemy = enemy4},
    {.map = MapId::River, .name = "The main bridge", .text = "Whoever holds the main bridge decides where this war goes next. Both sides know it.", .goalName = "the bridge", .x = 500, .z = 700, .r = 75, .win = {4, 5}, .limit = 25, .skill = 0, .enemy = enemy5},
    {.map = MapId::Mine, .name = "Slag heaps", .text = "Their observers sit on the northern slag heap and see everything we do. Take it from them, and expect air defence.", .goalName = "the northern slag heap", .x = 708, .z = 598, .r = 80, .win = {2, 0}, .limit = 23, .holder = 1, .skill = 0, .enemy = enemy6},
    {.map = MapId::River, .name = "Counterattack", .text = "They have thrown in everything they could find to win the bridge back. Do not let them have it.", .goalName = "the bridge", .x = 500, .z = 700, .r = 75, .win = {0, 2}, .limit = 18, .holder = 0, .skill = 1, .enemy = enemy7},
    {.map = MapId::Town, .name = "Headquarters", .text = "Their command post is in the factory at the northern end of town. Fight through the streets, take it, and the front collapses.", .goalName = "the command post", .x = 392, .z = 588, .r = 80, .win = {2, 0}, .limit = 30, .holder = 1, .skill = 1, .enemy = enemy8},
};
constexpr Recruit ALL_RECRUITS[] = {{KindId::UaSquad, 0}, {KindId::FpvTeam, 0}, {KindId::LelekaTeam, 1}, {KindId::Stugna, 1}, {KindId::Mtlb, 0}, {KindId::T64, 0}, {KindId::Bohdana, 1}, {KindId::Btr, 2}, {KindId::Bradley, 2}, {KindId::Gepard, 3}, {KindId::Bmd4, 4}, {KindId::Msta, 5}, {KindId::T90, 6}};
constexpr Rank ALL_RANKS[] = {{"Regular", 0}, {"Seasoned", 4}, {"Veteran", 9}, {"Elite", 16}};
constexpr KindId startArmy[] = {KindId::T64, KindId::Mtlb, KindId::UaSquad, KindId::UaSquad, KindId::FpvTeam};

} // namespace

std::span<const Mission> missions() { return ALL_MISSIONS; }
std::span<const Recruit> recruits() { return ALL_RECRUITS; }
std::span<const Rank> ranks() { return ALL_RANKS; }

const StartOfCampaign START{6, startArmy};
const Reward REWARD{.base = 11, .perStage = 3, .beaten = 7, .bounty = 0.25};
const Experience XP{.survived = 1, .won = 1, .kill = 2};

} // namespace kombat
