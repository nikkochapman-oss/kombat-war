#include "Players.h"

#include <cmath>
#include <utility>

#include "Kombat/Drones.h"
#include "Kombat/Leaving.h"
#include "Kombat/Listening.h"
#include "Kombat/Works.h"

using namespace kombat;

namespace {

constexpr Point LEFT_OF_THE_SQUARE = {460, 750};
constexpr Point BEHIND_THE_HOUSES = {355, 708}; // where the group of Assault begins
constexpr Point SHORT_OF_THE_SQUARE = {440, 730}; // where it gathers unseen in fog, before it strikes

Point ahead(Point from, double face, double metres) { return {from.x + std::sin(face) * metres, from.z - std::cos(face) * metres}; }

bool isOwn(const Unit& unit) { return unit.uid && unit.side == 0 && !unit.isAllied; }

/** Leads the group as a careful person might, within the limits of a computer. */
class Leader {
public:
    Leader(Battle& played, TestMission mission, Player player) : battle(played), leavesAtOnce(player == Player::Leaving), isWary(player == Player::Wary), isWaiting(player == Player::Late) {
        std::vector<Band>& bands = battle.plan->bands;
        const bool usesDrones = mission == TestMission::Drones; // his pilots work together as the enemy's do
        if (usesDrones) bands.push_back({Way::Fly, {}});
        const bool creepsUp = mission == TestMission::Assault && battle.conditions.weather == district::Weather::Fog;
        bands.push_back(isWaiting ? Band{Way::Defend, {BEHIND_THE_HOUSES}} : creepsUp ? Band{Way::Infiltrate, {SHORT_OF_THE_SQUARE}} : bandFor(mission));
        for (Unit& unit : battle.units) {
            if (isOwn(unit)) unit.band = static_cast<int>(bands.size()) - (usesDrones && unit.flies);
        }
        if (mission == TestMission::Assault) applyOrder(battle, order::Call{isWaiting ? Call{Call::Hold, BEHIND_THE_HOUSES} : Call{Call::Push, battle.goal}});
        if (mission == TestMission::Hold) applyOrder(battle, order::Call{{Call::Hold, LEFT_OF_THE_SQUARE}});
    }

    void beginTurn() {
        constexpr int LATE = 9; // rounds
        if (isWaiting && battle.turn > LATE) {
            isWaiting = false;
            battle.plan->bands.back() = bandFor(TestMission::Assault);
            applyOrder(battle, order::Call{{Call::Push, battle.goal}});
        }
        if (isGoing()) {
            battle.plan->bands.back() = {Way::Withdraw, {isRaid(battle) ? Point{650, 800} : Point{500, 882}}};
            recallDrones();
        }
        if (battle.plan->bands.back().way == Way::Defend) layAmbush();
        answerTheWindow();
        for (std::size_t i = 0; i < battle.casualties.size(); i++) help(battle.casualties[i].id);
        if (isWary) beWary();
    }

private:
    /** Out of a raid as soon as it is done. From elsewhere only in the row that measures leaving. */
    bool isGoing() const { return isTargetHit(battle) || (leavesAtOnce && mayLeave(battle)); }

    static Band bandFor(TestMission mission) {
        switch (mission) {
            case TestMission::Assault:
            case TestMission::Drones: return {Way::Assault, {}};
            case TestMission::Raid: return {Way::Assault, {{630, 677}}};
            case TestMission::Hold: return {Way::Defend, {{500, 745}}};
            case TestMission::FirstContact:
            case TestMission::FirstMorning: break;
        }
        return {Way::Defend, {}};
    }

    /** The one with the missiles watches the road, as long as nobody is in sight. From the school he lets the vehicle come to the bend first. */
    void layAmbush() {
        if (battle.plan->scriptedHit) return waitAtTheBend();
        for (Unit& unit : battle.units) {
            if (isOwn(unit) && weaponOf(kindOf(unit), WeaponId::Nlaw) && unit.ammo[WeaponId::Nlaw]) applyOrder(battle, order::Sector{unit.id, WeaponId::Nlaw, {495, 640}});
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

    /** Whoever is nearest goes and stops the bleeding. On the way out, he carries him. */
    void help(int id) {
        const Casualty& casualty = *findCasualty(battle, id);
        const bool isCarriedHome = isGoing() && !casualty.carrier && !isWayOut(battle, casualty);
        if (casualty.severity == Severity::Deadly || casualty.isSafe || (casualty.isStable && !isCarriedHome)) return;
        const Unit* helper = nullptr;
        for (const Unit& unit : battle.units) {
            if (isOwn(unit) && isActive(battle, unit) && !unit.carrying && gap(unit, casualty) < NEAR_ENOUGH && (!helper || gap(unit, casualty) < gap(*helper, casualty))) helper = &unit;
        }
        if (!helper) return;
        const int who = helper->id;
        const auto give = [&](const Order& order) { return findUnit(battle, who) && applyOrder(battle, order); };
        if (gap(*helper, casualty) > 4) give(order::Move{who, {casualty.x + 2, casualty.z}});
        if (!casualty.isStable) give(order::Treat{who, id});
        if (isCarriedHome) give(order::Lift{who, id});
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
    bool leavesAtOnce, isWary, isWaiting;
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

std::vector<int> play(Battle& battle, TestMission mission, Player player, int lastRound, int* hitByDrones) {
    const bool isLeading = player != Player::Passive && player != Player::Clumsy;
    std::optional<Leader> leader;
    if (isLeading) leader.emplace(battle, mission, player);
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
