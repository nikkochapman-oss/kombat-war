#include "Players.h"

#include "Kombat/Leaving.h"
#include "Rules.h"

using namespace kombat;

namespace {

constexpr Point LEFT_OF_THE_SQUARE = {460, 750};

bool isOwn(const Unit& unit) { return unit.uid && unit.side == 0 && !unit.isAllied; }

/** Leads the group as a careful person might, within the limits of a computer. */
class Leader {
public:
    Leader(Battle& played, const Task& given, bool leaves) : battle(played), task(given), leavesAtOnce(leaves) {
        battle.plan->bands.push_back(task.band);
        for (Unit& unit : battle.units) {
            if (isOwn(unit)) unit.band = static_cast<int>(battle.plan->bands.size());
        }
        if (task.call) applyOrder(battle, order::Call{*task.call});
        size = std::ranges::count_if(battle.units, isOwn);
    }

    void beginTurn() {
        if (task.breaksOff && 2 * std::ranges::count_if(battle.units, isOwn) <= size) applyOrder(battle, order::Retreat{});
        if (isGoing()) {
            battle.plan->bands.back() = {Way::Withdraw, {task.wayOut}};
            recallDrones();
        }
        if (battle.plan->bands.back().way == Way::Defend) layAmbush();
        for (int hands = 0; hands < MOST_HELPERS; hands++) { // the first one may not stop the bleeding, or not get there
            for (std::size_t i = 0; i < battle.casualties.size(); i++) help(battle.casualties[i].id);
        }
        if (isGoing()) walkOut();
    }

private:
    /** Out of a raid as soon as it is done. From elsewhere only in the row that measures leaving. */
    bool isGoing() const { return isTargetHit(battle) || isErrandDone(battle) || battle.isBrokenOff || (leavesAtOnce && mayLeave(battle)); }

    /** The one with the missiles watches the road, as long as nobody is in sight. */
    void layAmbush() {
        for (Unit& unit : battle.units) {
            if (isOwn(unit) && unit.ammo[WeaponId::Nlaw]) applyOrder(battle, order::Sector{unit.id, WeaponId::Nlaw, {495, 640}});
        }
    }

    void recallDrones() {
        std::vector<int> drones;
        for (const Unit& unit : battle.units) {
            if (unit.side == 0 && unit.pilot) drones.push_back(unit.id);
        }
        for (const int id : drones) applyOrder(battle, order::Recall{id});
    }

    static constexpr double NEAR_ENOUGH = 60; // metres, one turn on foot
    static constexpr int MOST_HELPERS = 3;    // for one casualty in one turn

    /** The last stretch. The computer likes a good place too much to leave it for the edge. */
    void walkOut() {
        std::vector<int> ids;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && !isWayOut(battle, unit)) ids.push_back(unit.id);
        }
        const double edge = areaOf(battle).bottom - 6;
        for (const int id : ids) {
            const Unit* unit = findUnit(battle, id); // somebody may have been hit while another one went
            if (!unit || edge - unit->z > NEAR_ENOUGH) continue;
            const Point out = {unit->x, edge};
            applyOrder(battle, order::Pose{id, Posture::Stand});
            applyOrder(battle, order::Move{id, out});
        }
    }

    /** Whoever is nearest goes and stops the bleeding. On the way out, he carries him. */
    void help(int id) {
        const Casualty casualty = *findCasualty(battle, id); // a copy, because others may go down before he is there
        const bool isCarriedHome = isGoing() && !casualty.carrier && !isWayOut(battle, casualty);
        if (casualty.severity == Severity::Deadly || casualty.isSafe || (casualty.isStable && !isCarriedHome)) return;
        const std::vector<int> watchers = whoCovers(battle, 0, casualty);
        const auto canGo = [&](const Unit& unit) { return watchers.empty() || unit.ammo[WeaponId::Smokeg] || gap(unit, casualty) < 4; }; // nobody runs into the same fire without smoke
        const Unit* helper = nullptr;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit) && !unit.carrying && canPay(unit, costOf(unit, Deed::Treat)) && canGo(unit) && gap(unit, casualty) < NEAR_ENOUGH && (!helper || gap(unit, casualty) < gap(*helper, casualty))) helper = &unit;
        }
        if (!helper) return;
        const int who = helper->id;
        const auto give = [&](const Order& order) { return findUnit(battle, who) && applyOrder(battle, order); };
        if (!watchers.empty() && gap(*helper, casualty) > 4) {
            const Point foe = *findUnit(battle, watchers.front());
            const double away = 9 / std::max(9.0, gap(casualty, foe));
            if (!give(order::Fire{who, WeaponId::Smokeg, Point{casualty.x + (foe.x - casualty.x) * away, casualty.z + (foe.z - casualty.z) * away}, FireMode::Burst})) return;
        }
        if (const Unit* going = findUnit(battle, who); going && gap(*going, casualty) > 4) give(order::Move{who, {casualty.x + 2, casualty.z}});
        if (!casualty.isStable) give(order::Treat{who, id});
        if (isCarriedHome) give(order::Lift{who, id});
        const Unit* there = findUnit(battle, who);
        if (there && !there->carrying) give(order::Sector{who, kindOf(there->kind).weapons[0].id, {there->x, there->z - 50}}); // he stays with him
    }

    Battle& battle;
    Task task;
    bool leavesAtOnce;
    std::ptrdiff_t size = 0;           // of the group
};

/** Everybody goes the same way at once, wherever it leads. */
void walkTogether(Battle& battle) {
    constexpr double STEP = 30;
    std::vector<int> ids;
    for (const Unit& unit : battle.units) {
        if (isOwn(unit)) ids.push_back(unit.id);
    }
    for (const int id : ids) {
        const Unit* unit = findUnit(battle, id);
        if (!unit) continue;
        const double share = std::min(1.0, STEP / std::max(1.0, gap(*unit, battle.goal)));
        applyOrder(battle, order::Move{id, {unit->x + (battle.goal.x - unit->x) * share, unit->z + (battle.goal.z - unit->z) * share}});
    }
}

} // namespace

Task taskFor(TestMission mission) {
    switch (mission) {
        case TestMission::Assault: return {{Way::Assault, {}}, Call{Call::Push, {500, 712}}, {500, 882}};
        case TestMission::Raid: return {{Way::Assault, {{630, 677}}}, {}, {650, 800}};
        case TestMission::Hold: return {{Way::Defend, {{500, 745}}}, Call{Call::Hold, LEFT_OF_THE_SQUARE}, {500, 882}};
        case TestMission::FirstContact: break;
    }
    return {{Way::Defend, {}}, {}, {500, 882}};
}

std::vector<int> play(Battle& battle, const Task& task, Player player, int lastRound) {
    const bool isAble = player == Player::Able || player == Player::Leaving;
    std::optional<Leader> leader;
    if (isAble) leader.emplace(battle, task, player == Player::Leaving);
    Commander everybody, allies(Commander::Whose::Allies);
    const auto size = std::ranges::count_if(battle.units, isOwn);
    std::vector<int> fallen;
    const auto beginTurn = [&] {
        if (leader) leader->beginTurn();
        if (player == Player::Clumsy) walkTogether(battle);
    };
    beginTurn();
    while (!battle.over && battle.turn <= lastRound) {
        Commander& commander = isAble || battle.side == 1 ? everybody : allies;
        if (commander.step(battle)) continue;
        const int round = battle.turn;
        applyOrder(battle, order::End{});
        if (battle.over || battle.turn > round) fallen.push_back(static_cast<int>(size - std::ranges::count_if(battle.units, isOwn) - std::ssize(battle.away)));
        if (!battle.over && battle.side == 0) beginTurn();
    }
    if (battle.over && std::ssize(fallen) < battle.turn) fallen.push_back(static_cast<int>(size - std::ranges::count_if(battle.units, isOwn) - std::ssize(battle.away)));
    return fallen;
}
