// The battles of the campaign. Goal::win is { the player, the enemy }: rounds of holding the place alone that win.
#include "Kombat/Campaign.h"

#include <numeric>

namespace kombat {
namespace {

using enum KindId;

Goal goalAt(std::string_view name, double x, double z, double r, std::array<int, 2> win, int limit, std::optional<int> holder = {}) {
    Goal goal;
    goal.name = name;
    goal.x = x;
    goal.z = z;
    goal.r = r;
    goal.win = win;
    goal.limit = limit;
    goal.holder = holder;
    return goal;
}

const std::vector<Mission>& all() {
    static const std::vector<Mission> MISSIONS = {
        {MapId::River, "First contact", "A Russian patrol is feeling its way towards a farm on our side of the river. Most of them have never been shot at. Keep them out of it.",
            goalAt("the farm", 340, 1000, 80, {0, 2}, 12, 0),
            {{1, Post::Home, RESERVIST, {Btr}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad}}, {4, Post::Home, CONSCRIPT, {RuSquad, RuSquad}}}},
        {MapId::River, "The west bridge", "The patrol came over the western bridge and has dug in there. Take it before they bring more across.",
            goalAt("the west bridge", 190, 528.6507720487214, 75, {3, 5}, 18),
            {{1, Post::Goal, RESERVIST, {RuSquad, RuSquad}}, {1, Post::Home, RESERVIST, {Btr, GhoulTeam}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad}}, {5, Post::Home, CONSCRIPT, {Btr, RuSquad, RuSquad, RuSquad}}}},
        {MapId::Treelines, "Trench line", "They have dug in among the tree lines. Break into their trench and hold it. They will not leave by themselves, and others are on their way.",
            goalAt("the trench", 528, 576, 75, {2, 0}, 20, 1),
            {{1, Post::Goal, RESERVIST, {RuSquad, RuSquad, Kornet}}, {1, Post::Home, REGULAR, {Bmd4}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad, GhoulTeam}},
                {4, Post::Home, CONSCRIPT, {Btr, Btr, RuSquad, RuSquad, RuSquad}}}},
        {MapId::Village, "The village", "Tanks are reported for the first time. They are coming down the village street in three waves. Hold the square until relief arrives.",
            goalAt("the village square", 500, 700, 75, {0, 2}, 16, 0),
            {{1, Post::Home, REGULAR, {T90}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad, RuSquad}}, {1, Post::Home, RESERVIST, {Btr, GhoulTeam, ZalaTeam}},
                {5, Post::Home, RESERVIST, {T90, Bmd4, RuSquad, RuSquad, LancetTeam}}, {9, Post::Home, CONSCRIPT, {T90, Btr, RuSquad, RuSquad, RuSquad, GhoulTeam}}}},
        {MapId::River, "The main bridge", "Whoever holds the main bridge decides where this war goes next. Both sides know it, and they have more to throw at it.",
            goalAt("the bridge", 500, 700, 75, {4, 5}, 25),
            {{1, Post::Home, REGULAR, {T90, Bmd4}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad, RuSquad}}, {1, Post::Home, RESERVIST, {Btr, Msta, GhoulTeam, ZalaTeam}},
                {4, Post::Home, CONSCRIPT, {Btr, RuSquad, RuSquad, RuSquad}}, {8, Post::Home, RESERVIST, {T90, Bmd4, RuSquad, RuSquad, LancetTeam}}}},
        {MapId::Mine, "Slag heaps", "Their observers sit on the northern slag heap and see everything we do. Take it from them, and expect air defence.",
            goalAt("the northern slag heap", 708, 598, 80, {2, 0}, 24, 1),
            {{1, Post::Goal, RESERVIST, {RuSquad, RuSquad, RuSquad}}, {1, Post::Goal, REGULAR, {Kornet, Verba}}, {1, Post::Home, RESERVIST, {Bmd4, Btr, Msta, LancetTeam}, {Upgrade::Screens}},
                {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad}}, {4, Post::Home, RESERVIST, {T90, Bmd4}, {Upgrade::Cage}}, {4, Post::Home, CONSCRIPT, {Btr, RuSquad, RuSquad, RuSquad, RuSquad, GhoulTeam}}, {8, Post::Home, RESERVIST, {T90, Btr}}}},
        {MapId::River, "Counterattack", "They have thrown in everything they could find to win the bridge back: good crews, bad crews, and cooks with rifles. Do not let them have it.",
            goalAt("the bridge", 500, 700, 75, {0, 3}, 18, 0),
            {{1, Post::Home, SEASONED, {T90}, {Upgrade::Cage, Upgrade::Bricks}}, {1, Post::Home, RESERVIST, {Bmd4, Btr, Msta, GhoulTeam, LancetTeam, ZalaTeam}, {Upgrade::Cage}},
                {1, Post::Home, CONSCRIPT, {T90, RuSquad, RuSquad, RuSquad, RuSquad}}, {5, Post::Home, CONSCRIPT, {Btr, RuSquad, RuSquad, RuSquad, GhoulTeam}},
                {9, Post::Home, RESERVIST, {Bmd4, RuSquad, RuSquad}, {Upgrade::Cage}}, {13, Post::Home, RESERVIST, {T90, Bmd4}}, {13, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad, GhoulTeam}}}},
        {MapId::Town, "Headquarters", "Their command post is in the factory at the northern end of town, and the guards know their trade. Fight through the streets, take it, and the front collapses.",
            goalAt("the command post", 392, 588, 80, {2, 0}, 30, 1),
            {{1, Post::Goal, SEASONED, {RuSquad, RuSquad}}, {1, Post::Goal, REGULAR, {Kornet, Verba}}, {1, Post::Home, SEASONED, {T90}, {Upgrade::Cage, Upgrade::Bricks, Upgrade::Jammer}},
                {1, Post::Home, RESERVIST, {Bmd4, Btr, Msta, LancetTeam, ZalaTeam}, {Upgrade::Cage}}, {1, Post::Home, CONSCRIPT, {RuSquad, RuSquad, RuSquad}},
                {7, Post::Home, CONSCRIPT, {Btr, RuSquad, RuSquad, RuSquad}}, {12, Post::Home, RESERVIST, {T90, Bmd4, RuSquad, RuSquad, GhoulTeam, LancetTeam}, {Upgrade::Cage}}}},
    };
    return MISSIONS;
}

} // namespace

std::span<const Mission> missions() { return all(); }

std::size_t enemiesIn(const Mission& mission) {
    return std::accumulate(mission.enemy.begin(), mission.enemy.end(), std::size_t{0}, [](std::size_t sum, const Group& group) { return sum + group.kinds.size(); });
}

} // namespace kombat
