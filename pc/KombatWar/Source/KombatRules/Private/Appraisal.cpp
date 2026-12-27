#include <iterator>
#include <utility>

#include "Commanding.h"

namespace kombat {
namespace {

constexpr double CREWMAN = .2; // share of a vehicle's worth that one of its crew stands for

/** Worth of losing so many soldiers or so much of the hull. Finishing a vehicle off counts extra. */
double worthOfLoss(const Unit& unit, double amount) {
    const double share = unit.men.empty() ? amount / kindOf(unit).hp * (amount >= unit.hp ? 1.6 : 1) : amount / static_cast<double>(unit.men.size());
    return share * worthOf(unit);
}

/** Nothing if the shot is not allowed. */
std::optional<double> valueOf(const Situation& now, const Unit& unit, const Weapon& weapon, const Target& target) {
    const Expected expected = expectedResult(now.battle, unit, weapon, target, &now.known);
    if (expected.why != Refusal::Allowed) return std::nullopt;
    const bool hitsHull = expected.dmg > 0;
    double value = 0;
    if (hitsHull) value += *expected.p * worthOfLoss(*target.unit, std::min(target.unit->hp, expected.dmg * expected.shots));
    if (expected.kill > 0) value += expected.kill * worthOfLoss(*target.unit, target.unit->hp);
    if (expected.inside > 0) value += expected.inside * CREWMAN * worthOf(*target.unit);
    if (expected.men > 0) value += worthOfLoss(*target.unit, expected.men);
    const double blastOdds = weapon.scatter > 10 ? .55 : expected.p.value_or(.9);
    for (const auto [foe, amount] : expected.foes) {
        if (!(foe == target.unit && hitsHull)) value += worthOfLoss(*foe, amount) * blastOdds;
    }
    for (const auto [friendly, amount] : expected.own) value -= 2 * worthOfLoss(*friendly, amount);
    if (weapon.suicide) value -= worthOf(unit) * .5;
    if (weapon.ammo) value -= weapon.ammo <= 2 ? .8 : .25; // save the few missiles for what deserves them
    return value;
}

/** What a soldier's points are worth who can fire this often: the first burst counts most. */
double worthOfVolleys(const Unit& unit, const Weapon& weapon) {
    if (!usesPoints(unit) || weapon.ammo || !weapon.points) return 1;
    constexpr double SUM[] = {1, 1, 1.7, 2.2, 2.5};
    return SUM[std::min<std::size_t>(static_cast<std::size_t>(unit.points / weapon.points), std::size(SUM) - 1)];
}

/** Share of `unit` that one of `foe`'s weapons could destroy in one turn, given a clear shot. */
double menaceOf(const Battle& battle, const Weapon& weapon, const Unit& foe, const Unit& unit) {
    const double chance = hitChance(battle, foe, weapon, unit), rounds = weapon.perMan > 0 ? alive(foe) * weapon.perMan : weapon.shots;
    if (!kindOf(unit).inf) return chance * hullHit(battle, foe, weapon, unit, plateOf(foe, unit, weapon)) * rounds / unit.hp;
    if (weapon.perMan > 0) return alive(foe) * weapon.perMan * .8 * chance / alive(unit);
    if (weapon.blast) return weapon.blast->severe / 40 * (1 - coverOf(*battle.map, unit, weapon.airburst, nullptr) * .85) * weapon.acc;
    return chance * weapon.shots * .8 / alive(unit);
}

} // namespace

double worthOf(const Unit& unit) { return kindOf(unit).worth; }

std::vector<const Unit*> onTheGround(const std::vector<const Unit*>& units) {
    std::vector<const Unit*> grounded;
    std::ranges::copy_if(units, std::back_inserter(grounded), [](const Unit* unit) { return !kindOf(*unit).air; });
    return grounded;
}

// ── What is a shot worth? ──

std::optional<Shot> bestShot(const Situation& now, const Unit& unit, WeaponSlot slot) {
    std::vector<bool> inView;
    for (const Unit* foe : now.foes) inView.push_back(hasLine(now.battle, unit, *foe));
    std::optional<Shot> best;
    const auto consider = [&](const Weapon& weapon, const Target& target, double share) {
        const std::optional<double> value = valueOf(now, unit, weapon, target);
        if (value && *value * share > (best ? best->value : WORTH_FIRING)) best = Shot{*value * share, weapon, target};
    };
    for (const Weapon& weapon : kindOf(unit).weapons) {
        const bool canSnap = hasMode(weapon, FireMode::Snap) && whyNoWeapon(unit, inMode(weapon, FireMode::Snap)) == Refusal::Allowed;
        if (weapon.slot != slot || weapon.clouds || (whyNoWeapon(unit, weapon) != Refusal::Allowed && !canSnap)) continue;
        for (std::size_t i = 0; i < now.foes.size(); i++) {
            const Unit& foe = *now.foes[i];
            if ((weapon.need == Need::Los && !inView[i]) || gap(unit, foe) > weapon.range + .5) continue;
            if (!usesPoints(unit)) consider(weapon, foe, 1);
            else {
                for (const FireMode mode : {FireMode::Burst, FireMode::Snap, FireMode::Aimed}) {
                    if (!hasMode(weapon, mode)) continue;
                    const Weapon way = inMode(weapon, mode);
                    if (canPay(unit, way.points)) consider(way, foe, worthOfVolleys(unit, way));
                }
            }
            if (weapon.area && !kindOf(foe).air) consider(weapon, Point(foe), .98); // aiming at the ground beside a squad never misses outright
        }
    }
    return best;
}

double nextShotValue(const Situation& now, Unit& unit) {
    const bool hasAction = std::exchange(unit.main, true);
    const double points = std::exchange(unit.points, pointsAt(unit.skill));
    const std::optional<Shot> shot = bestShot(now, unit, WeaponSlot::Main);
    unit.main = hasAction;
    unit.points = points;
    return shot ? shot->value : 0;
}

// ── How dangerous is a place? ──

double menace(const Battle& battle, const Unit& foe, const Unit& unit) {
    const double distance = gap(foe, unit);
    double worst = 0;
    for (const Weapon& weapon : kindOf(foe).weapons) {
        if (weapon.slot != WeaponSlot::Main || weapon.clouds || weapon.suicide || weapon.arc || whyNoMatch(weapon, kindOf(unit)) != Refusal::Allowed) continue;
        if (distance <= weapon.range && distance >= weapon.min) worst = std::max(worst, menaceOf(battle, weapon, foe, unit));
    }
    return std::min(1.0, worst);
}

double dangerTo(const Situation& now, const Unit& unit) {
    const auto canHurt = [&](const Unit& foe) {
        const bool isAirDefence = std::ranges::any_of(kindOf(foe).weapons, &Weapon::antiAir);
        return !kindOf(foe).air && (!kindOf(unit).air || isAirDefence);
    };
    double danger = 0;
    for (const Unit* foe : now.foes) {
        if (canHurt(*foe) && gap(*foe, unit) < 750 && hasLine(now.battle, *foe, unit)) danger += menace(now.battle, *foe, unit);
    }
    return danger;
}

bool isWatched(const Situation& now, const Unit& unit, double within) {
    return std::ranges::any_of(now.foes, [&](const Unit* foe) { return !kindOf(*foe).air && gap(*foe, unit) < within && hasLine(now.battle, *foe, unit); });
}

} // namespace kombat
