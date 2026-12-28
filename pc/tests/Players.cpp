#include "Players.h"

#include <cmath>
#include <utility>

#include "Kombat/Drones.h"
#include "Kombat/Leaving.h"
#include "Kombat/Listening.h"
#include "Kombat/Works.h"
#include "Rules.h"

using namespace kombat;

namespace {

constexpr Point LEFT_OF_THE_SQUARE = {460, 750};

Point ahead(Point from, double face, double metres) { return {from.x + std::sin(face) * metres, from.z - std::cos(face) * metres}; }

bool isOwn(const Unit& unit) { return unit.uid && unit.side == 0 && !unit.isAllied; }

/** Leads the group as a careful person might, within the limits of a computer. */
class Leader {
public:
    Leader(Battle& played, const Task& given, Player player) : battle(played), task(given), leavesAtOnce(player == Player::Leaving), isWary(player == Player::Wary), isWaiting(player == Player::Late) {
        std::vector<Band>& bands = battle.plan->bands;
        if (task.fliesTogether) bands.push_back({Way::Fly, {}});
        bands.push_back(isWaiting ? Band{Way::Defend, {task.waitsAt}} : task.band);
        for (Unit& unit : battle.units) {
            if (isOwn(unit)) unit.band = static_cast<int>(bands.size()) - (task.fliesTogether && unit.flies);
        }
        if (task.call) applyOrder(battle, order::Call{isWaiting ? Call{Call::Hold, task.waitsAt} : *task.call});
        size = std::ranges::count_if(battle.units, isOwn);
    }

    void beginTurn() {
        constexpr int LATE = 9; // rounds
        if (task.breaksOff && 2 * std::ranges::count_if(battle.units, isOwn) <= size) applyOrder(battle, order::Retreat{});
        if (isWaiting && battle.turn > LATE) {
            isWaiting = false;
            battle.plan->bands.back() = task.band;
            if (task.call) applyOrder(battle, order::Call{*task.call});
        }
        if (isGoing()) {
            battle.plan->bands.back() = {Way::Withdraw, {task.wayOut}};
            recallDrones();
        }
        if (battle.plan->bands.back().way == Way::Defend) layAmbush();
        answerTheWindow();
        for (int hands = 0; hands < MOST_HELPERS; hands++) { // the first one may not stop the bleeding, or not get there
            for (std::size_t i = 0; i < battle.casualties.size(); i++) help(battle.casualties[i].id);
        }
        if (isGoing()) walkOut();
        if (isWary) beWary();
    }

private:
    /** Out of a raid as soon as it is done. From elsewhere only in the row that measures leaving. */
    bool isGoing() const { return isTargetHit(battle) || isErrandDone(battle) || battle.isBrokenOff || (leavesAtOnce && mayLeave(battle)); }

    /** The one with the missiles watches the road, as long as nobody is in sight. From the school he lets the vehicle come to the bend first. */
    void layAmbush() {
        if (battle.plan->scriptedHit) return waitAtTheBend();
        for (Unit& unit : battle.units) {
            if (isOwn(unit) && weaponOf(kindOf(unit), WeaponId::Nlaw) && unit.ammo[WeaponId::Nlaw]) applyOrder(battle, order::Sector{unit.id, WeaponId::Nlaw, task.road});
        }
    }

    void waitAtTheBend() {
        constexpr double AT_THE_BEND = 130; // metres
        std::vector<int> people;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit)) people.push_back(unit.id);
        }
        for (const WeaponId rocket : {WeaponId::Nlaw, WeaponId::Law}) {
            for (const int id : people) {
                const auto vehicle = std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.side == 1 && unit.men.empty(); });
                const Unit* unit = findUnit(std::as_const(battle), id);
                if (unit && vehicle != battle.units.end() && gap(*unit, *vehicle) < AT_THE_BEND) applyOrder(battle, order::Fire{id, rocket, vehicle->id});
            }
        }
    }

    /** Whoever sees the one at the window fires a rocket into it or keeps his head down, so that the medic can go out to the man he has hit. */
    void answerTheWindow() {
        std::vector<int> people;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit) && unit.kind != KindId::UaMedic) people.push_back(unit.id);
        }
        for (const int id : people) {
            const Unit* shooter = findUnit(std::as_const(battle), battle.shooter);
            if (!shooter || !isFighting(*shooter) || applyOrder(battle, order::Fire{id, WeaponId::Law, battle.shooter})) return;
            applyOrder(battle, order::Suppress{id, kindOf(findUnit(std::as_const(battle), id)->kind).weapons[0].id, *shooter});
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

    /** Whoever is nearest goes and stops the bleeding. On the way out he carries whoever still bleeds, and those whom they have come for. */
    void help(int id) {
        const Casualty casualty = *findCasualty(battle, id); // a copy, because others may go down before he is there
        const bool isCarriedHome = isGoing() && !casualty.carrier && !isWayOut(battle, casualty) && (isSought(battle, casualty) || !casualty.isStable);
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
        if (isCarriedHome && (isSought(battle, casualty) || !findCasualty(battle, id)->isStable)) give(order::Lift{who, id}); // whoever was treated comes along by himself
        const Unit* there = findUnit(battle, who);
        if (there && !there->carrying) give(order::Sector{who, kindOf(there->kind).weapons[0].id, {there->x, there->z - 50}}); // he stays with him
    }

    /** Listens, runs the jammer while an attack drone is about, and hides whoever is near one. */
    void beWary() {
        constexpr double DANGER = 140;  // metres from it
        constexpr double GUESSED = 100; // metres to one that is heard and not seen
        std::vector<Point> drones;
        for (const Heard& heard : heardBy(battle, 0)) {
            const Unit &drone = *findUnit(std::as_const(battle), heard.drone), &listener = *findUnit(std::as_const(battle), heard.by);
            if (kindOf(drone).weapons.empty()) continue;
            drones.push_back(seen(battle, 0, drone) ? Point(drone) : ahead(listener, heard.face, GUESSED));
        }
        std::vector<int> people;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit)) people.push_back(unit.id);
        }
        for (const int id : people) {
            applyOrder(battle, order::Jam{id, !drones.empty()});
            const Unit& unit = *findUnit(std::as_const(battle), id);
            if (std::ranges::any_of(drones, [&](Point drone) { return gap(drone, unit) < DANGER; })) hide(id);
        }
    }

    /** Into the nearest trench or cellar that he can reach, or flat on the ground where he is. */
    void hide(int id) {
        const auto unit = [&] { return findUnit(std::as_const(battle), id); };
        const Reach reach = flood(battle, *unit(), unit()->left * .8);
        const Work* nearest = nullptr;
        for (const Work& work : battle.works) {
            const bool isFree = std::ranges::none_of(battle.units, [&](const Unit& other) { return other.id != id && gap(other, work) < detailsOf(work.kind).r; });
            if (isFree && reach.cost[cellAt(work)] < reach.limit && (!nearest || gap(work, *unit()) < gap(*nearest, *unit()))) nearest = &work;
        }
        if (nearest && gap(*nearest, *unit()) > detailsOf(nearest->kind).r) applyOrder(battle, order::Move{id, *nearest});
        if (!unit()) return;
        applyOrder(battle, order::Pose{id, Posture::Prone});
        applyOrder(battle, order::Sector{id, kindOf(unit()->kind).weapons[0].id, ahead(*unit(), unit()->aim, 50)}); // and stays there
    }

    Battle& battle;
    Task task;
    bool leavesAtOnce, isWary, isWaiting;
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

/** People of the group whom a drone has struck. */
int struckByDrones(const std::vector<Event>& events) {
    bool isDrone = false;
    int struck = 0;
    for (const Event& event : events) {
        if (const event::Shot* shot = std::get_if<event::Shot>(&event)) isDrone = shot->suicide;
        struck += isDrone && (std::holds_alternative<event::Down>(event) || std::holds_alternative<event::Grazed>(event));
    }
    return struck;
}

} // namespace

Task taskFor(TestMission mission) {
    constexpr Point SQUARE = {500, 712};
    switch (mission) {
        case TestMission::Assault: return {.band = {Way::Assault, {}}, .call = Call{Call::Push, SQUARE}, .wayOut = {500, 882}, .waitsAt = {355, 708}};
        case TestMission::Raid: return {.band = {Way::Assault, {{630, 677}}}, .wayOut = {650, 800}};
        case TestMission::Hold: return {.band = {Way::Defend, {{500, 745}}}, .call = Call{Call::Hold, LEFT_OF_THE_SQUARE}, .wayOut = {500, 882}};
        case TestMission::Drones: return {.band = {Way::Assault, {}}, .wayOut = {500, 882}, .fliesTogether = true};
        case TestMission::FirstContact:
        case TestMission::FirstMorning: break;
    }
    return {.band = {Way::Defend, {}}, .wayOut = {500, 882}};
}

std::vector<int> play(Battle& battle, const Task& task, Player player, int lastRound, int* hitByDrones) {
    const bool isLeading = player != Player::Passive && player != Player::Clumsy;
    std::optional<Leader> leader;
    if (isLeading) leader.emplace(battle, task, player);
    Commander everybody, allies(Commander::Whose::Allies);
    const auto size = std::ranges::count_if(battle.units, isOwn);
    std::vector<int> fallen;
    const auto beginTurn = [&] {
        if (leader) leader->beginTurn();
        if (player == Player::Clumsy) walkTogether(battle);
    };
    beginTurn();
    while (!battle.over && battle.turn <= lastRound) {
        Commander& commander = isLeading || battle.side == 1 ? everybody : allies;
        if (const std::optional<Outcome> outcome = commander.step(battle)) {
            if (hitByDrones && battle.side == 1) *hitByDrones += struckByDrones(outcome->events);
            continue;
        }
        const int round = battle.turn;
        applyOrder(battle, order::End{});
        if (battle.over || battle.turn > round) fallen.push_back(static_cast<int>(size - std::ranges::count_if(battle.units, isOwn) - std::ssize(battle.away)));
        if (!battle.over && battle.side == 0) beginTurn();
    }
    if (battle.over && std::ssize(fallen) < battle.turn) fallen.push_back(static_cast<int>(size - std::ranges::count_if(battle.units, isOwn) - std::ssize(battle.away)));
    return fallen;
}
