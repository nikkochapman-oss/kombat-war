// How somebody moves whom nobody can stop: straight at the nearest enemy, and he fires for as long as he has time.
#include <iterator>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double CLOSES_IN = 9;       // metres from the enemy at which he stops running
constexpr double KEPT_FOR_FIRE = 5.6; // points that he does not run away with: a burst, and a little for a detour
constexpr int MOST_LEGS = 3;          // times that he sets off again in one turn, since a new enemy in sight stops him

const Unit* nearestEnemy(const Battle& battle, const Unit& unit) {
    const Unit* nearest = nullptr;
    for (const Unit& foe : battle.units) {
        if (foe.side == unit.side || !isFighting(foe) || kindOf(foe).air || !seen(battle, unit.side, foe)) continue;
        if (!nearest || gap(foe, unit) < gap(*nearest, unit)) nearest = &foe;
    }
    return nearest;
}

/** Would it hurt a friend badly? What it does to himself he does not ask. */
bool isTooCloseToFriends(const Battle& battle, const Unit& unit, const Weapon& weapon, Point at) {
    return weapon.blast && std::ranges::any_of(battle.units, [&](const Unit& other) { return other.side == unit.side && other.id != unit.id && !kindOf(other).air && gap(other, at) < weapon.blast->severe; });
}

/** What he grabs: against people a grenade first and then his rifle, against a vehicle whatever hurts it most. */
const Weapon* grab(const Battle& battle, const Unit& unit, const Unit& target) {
    const Weapon* best = nullptr;
    double most = 0;
    for (const Weapon* carried : weaponsOf(unit)) {
        const Weapon& weapon = *carried;
        if (weapon.clouds || whyNoWeapon(unit, weapon) != Refusal::Allowed || whyNoShot(battle, unit, weapon, target) != Refusal::Allowed) continue;
        if (isTooCloseToFriends(battle, unit, weapon, target) || (weapon.blast && gap(unit, target) <= weapon.blast->lethal)) continue;
        const bool isLauncher = weapon.blast && !weapon.arc;
        const double value = target.men.empty() ? hullHit(battle, unit, weapon, target, plateOf(unit, target, weapon)) : isLauncher ? 0 : weapon.arc ? 2 : 1;
        if (value > most) {
            best = &weapon;
            most = value;
        }
    }
    return best;
}

/** Runs until he is close, or has only enough time left to fire. */
void run(Battle& battle, int id, std::vector<Event>& events) {
    for (int leg = 0; leg < MOST_LEGS; leg++) {
        Unit* unit = findUnit(battle, id);
        if (!unit || battle.over) return;
        const Charge charge = chargeOf(battle, *unit);
        if (charge.path.empty()) return;
        if (unit->posture != Posture::Stand) {
            if (std::optional<Outcome> up = doPose(battle, *unit, Posture::Stand)) std::ranges::move(up->events, std::back_inserter(events));
        }
        std::optional<Outcome> moved = doMove(battle, *unit, charge.path.back());
        if (!moved) return;
        std::ranges::move(moved->events, std::back_inserter(events));
    }
}

void fireAway(Battle& battle, int id, std::vector<Event>& events) {
    for (;;) {
        Unit* unit = findUnit(battle, id);
        if (!unit || battle.over) return;
        const Unit* target = nearestEnemy(battle, *unit);
        const Weapon* weapon = target ? grab(battle, *unit, *target) : nullptr;
        std::optional<Outcome> fired = weapon ? doFire(battle, *unit, *weapon, *target) : std::nullopt;
        if (!fired) return;
        std::ranges::move(fired->events, std::back_inserter(events));
    }
}

} // namespace

Charge chargeOf(const Battle& battle, const Unit& unit) {
    const Unit* target = nearestEnemy(battle, unit);
    const Point goal = target ? Point(*target) : Point(battle.goal);
    const double distance = gap(unit, goal);
    Charge charge{{}, target ? target->id : 0};
    Unit runner = unit;
    runner.posture = Posture::Stand;
    runner.points -= KEPT_FOR_FIRE + (unit.posture == Posture::Stand ? 0 : costOf(unit, Deed::Pose));
    if (runner.points <= 0 || distance <= CLOSES_IN) return charge;
    settle(runner);
    const Point to = {goal.x + (unit.x - goal.x) * CLOSES_IN / distance, goal.z + (unit.z - goal.z) * CLOSES_IN / distance};
    if (std::optional<Route> way = route(battle, runner, flood(battle, runner, runner.left), to)) charge.path = std::move(way->points);
    return charge;
}

void runWild(Battle& battle, Outcome& outcome) {
    const std::vector<Entry> order = battle.order;
    const std::size_t given = battle.orders.size();
    for (std::size_t place = battle.at; place < order.size() && order[place].side == battle.side; place++) {
        Unit* unit = findUnit(battle, order[place].id);
        if (!unit || !isOffTheLeash(*unit)) continue;
        battle.running = unit->id;
        run(battle, battle.running, outcome.events);
        fireAway(battle, battle.running, outcome.events);
        if (Unit* still = findUnit(battle, battle.running)) still->wild--;
    }
    battle.running = 0;
    battle.orders.erase(battle.orders.begin() + static_cast<std::ptrdiff_t>(given), battle.orders.end()); // nobody gave them, and a replay comes to the same
}

} // namespace kombat
