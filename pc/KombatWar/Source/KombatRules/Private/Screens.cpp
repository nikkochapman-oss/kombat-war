#include "Commanding.h"

namespace kombat {
namespace {

/** Where to aim smoke so that it lands between a unit and the foe that threatens it. */
Point screenPoint(const Weapon& weapon, Point unit, Point foe) {
    const double distance = gap(unit, foe), ahead = weapon.throwTo > 0 ? weapon.throwTo : std::min(weapon.still ? 70.0 : 28.0, distance / 2), t = ahead / distance;
    return {unit.x + (foe.x - unit.x) * t, unit.z + (foe.z - unit.z) * t};
}

/** An enemy with a clear shot at a unit, and what that is expected to cost. */
struct Threat {
    Unit* victim = nullptr;
    const Unit* foe = nullptr;
    double loss = 0;
};

constexpr double TOGETHER = 25; // metres within which a hand grenade's smoke helps other soldiers too

/** Launchers cover the unit itself, a soldier's grenade also those beside him, and artillery smoke covers its friends. */
std::vector<Threat> threatsTo(const Situation& now, Unit& unit, const Weapon& smoke) {
    std::vector<Threat> threats;
    const auto add = [&](Unit& victim) {
        for (const Unit* foe : now.foes) {
            if (!kindOf(*foe).air && hasLine(now.battle, *foe, victim)) threats.push_back({&victim, foe, menace(now.battle, *foe, victim) * worthOf(victim) * (.5 + health(victim) / 2)});
        }
    };
    if (smoke.still) {
        for (Unit& other : now.battle.units) {
            if (other.side == unit.side && &other != &unit && !kindOf(other).air) add(other);
        }
        return threats;
    }
    add(unit);
    for (Unit& other : now.battle.units) {
        if (isSoldier(unit) && isSoldier(other) && &other != &unit && other.side == unit.side && gap(other, unit) < TOGETHER) add(other);
    }
    return threats;
}

/** What the clouds of a smoke weapon save by taking away the enemy's view. */
double savedBy(const Battle& battle, const std::vector<Point>& spots, const Weapon& weapon, const std::vector<Threat>& threats) {
    std::vector<Smoke> smokes;
    for (const Point spot : spots) smokes.push_back({spot, weapon.cloudR, SMOKE_ROUNDS});
    const Field screened(*battle.map, smokes);
    double saved = 0;
    for (const auto [victim, foe, loss] : threats) saved += hasLine(screened, *foe, *victim) ? 0 : loss;
    return saved;
}

} // namespace

std::optional<Shot> smokePlan(const Situation& now, Unit& unit) {
    const auto weapon = std::ranges::find_if(kindOf(unit).weapons, [&](const Weapon& other) { return other.clouds && whyNoWeapon(unit, other) == Refusal::Allowed; });
    if (weapon == kindOf(unit).weapons.end()) return std::nullopt;
    const std::vector<Threat> threats = threatsTo(now, unit, *weapon);
    const std::vector<const Unit*> grounded = onTheGround(now.foes);
    const Situation onGround{now.battle, grounded, now.known, now.memory, now.wishes};
    std::optional<Shot> best;
    for (const auto [victim, foe, loss] : threats) {
        if (loss < .8 || gap(*victim, *foe) < 60) continue;
        const Point aim = screenPoint(*weapon, *victim, *foe);
        if (weapon->throwTo == 0 && whyNoShot(now.battle, unit, *weapon, aim) != Refusal::Allowed) continue;
        const double value = savedBy(now.battle, cloudSpots(*victim, *weapon, aim), *weapon, threats) - .6 * nextShotValue(onGround, *victim);
        if (value > (best ? best->value : 1)) best = Shot{value, *weapon, aim};
    }
    return best;
}

} // namespace kombat
