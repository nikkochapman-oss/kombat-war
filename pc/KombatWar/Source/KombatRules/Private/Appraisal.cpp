#include <iterator>
#include <utility>

#include "Commanding.h"

namespace kombat {
namespace {

constexpr double CREWMAN = .2; // share of a vehicle's worth that one of its crew stands for
constexpr double GRUDGE = .4;  // how much more an enemy is worth for each round in which experienced soldiers have seen him fire
constexpr int LONGEST_GRUDGE = 3;
constexpr double LOOKOUT = .5; // weight of an enemy who may be at the goal, against one who has been seen
constexpr double IN_THE_OPEN = 240; // metres at which somebody is noticed who does not hide
constexpr double EYE_HEIGHT = 1.4;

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

/** Whoever has given himself away is hit first, by those who have learned to watch for it. */
double grudgeAgainst(const Situation& now, const Unit& unit, const Unit& foe) {
    const auto sighting = now.memory.find(foe.id);
    if (!isSoldier(unit) || unit.skill < SEASONED || sighting == now.memory.end()) return 1;
    return 1 + GRUDGE * std::min(sighting->second.shots, LONGEST_GRUDGE);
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

namespace {

/** Metres within which he is to fire now, whatever his weapon could reach. */
double opensWithin(const Situation& now, const Unit& unit) {
    const auto wish = now.wishes.find(unit.id);
    return wish == now.wishes.end() || wish->second.opensWithin == 0 ? MW + MH : wish->second.opensWithin;
}

} // namespace

std::optional<Shot> bestShot(const Situation& now, const Unit& unit, WeaponSlot slot) {
    const double reach = opensWithin(now, unit);
    const bool isRolling = now.battle.rules == RuleSet::Pc && unit.men.empty() && unit.moved; // its big gun does not find people before it has stood for a round: whoever sees it drive up has a turn to act
    std::vector<bool> inView;
    for (const Unit* foe : now.foes) inView.push_back(hasLine(now.battle, unit, *foe));
    std::optional<Shot> best;
    const auto consider = [&](const Weapon& weapon, const Target& target, double share) {
        const std::optional<double> value = valueOf(now, unit, weapon, target);
        if (value && *value * share > (best ? best->value : WORTH_FIRING)) best = Shot{*value * share, weapon, target};
    };
    for (const Weapon* carried : weaponsOf(unit)) {
        const Weapon& weapon = *carried;
        const bool canSnap = hasMode(weapon, FireMode::Snap) && whyNoWeapon(unit, inMode(weapon, FireMode::Snap)) == Refusal::Allowed;
        if (weapon.slot != slot || weapon.clouds || (whyNoWeapon(unit, weapon) != Refusal::Allowed && !canSnap)) continue;
        for (std::size_t i = 0; i < now.foes.size(); i++) {
            const Unit& foe = *now.foes[i];
            if ((weapon.need == Need::Los && !inView[i]) || gap(unit, foe) > std::min(weapon.range + .5, reach)) continue;
            if (isRolling && slot == WeaponSlot::Main && isSoldier(foe) && !kindOf(unit).air) continue;
            const double grudge = grudgeAgainst(now, unit, foe);
            if (!usesPoints(unit)) consider(weapon, foe, 1);
            else {
                for (const FireMode mode : {FireMode::Burst, FireMode::Snap, FireMode::Aimed}) {
                    if (!hasMode(weapon, mode) || (mode == FireMode::Aimed && unit.skill < REGULAR)) continue; // poor soldiers just let fly
                    const Weapon way = inMode(weapon, mode);
                    if (canPay(unit, way.points)) consider(way, foe, worthOfVolleys(unit, way) * grudge);
                }
            }
            if (weapon.area && !kindOf(foe).air) consider(weapon, Point(foe), .98); // aiming at the ground beside a squad never misses outright
        }
    }
    return best;
}

double nextShotValue(const Situation& now, Unit& unit) {
    const bool hasAction = std::exchange(unit.main, true);
    const double points = std::exchange(unit.points, poolOf(unit));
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

double eyesOn(const Situation& now, const Unit& unit) {
    const double within = foundWithin(unit) > 0 ? foundWithin(unit) : IN_THE_OPEN;
    const auto isNoticedFrom = [&](Point eye) { return gap(eye, unit) < within && clear(now.battle, eye, EYE_HEIGHT, unit, bodyOf(unit)); };
    double exposure = isNoticedFrom(now.battle.goal) ? LOOKOUT : 0;
    for (const auto& [id, sighting] : now.memory) exposure += isNoticedFrom(sighting);
    return exposure;
}

// ── What is there to watch? ──

std::optional<Point> targetToSuppress(const Situation& now, const Unit& unit, const Weapon& weapon) {
    std::optional<Point> best;
    double most = 0;
    for (const auto& [id, sighting] : now.memory) {
        const Unit* foe = now.known.contains(id) ? findUnit(std::as_const(now.battle), id) : nullptr;
        if (gap(sighting, unit) > opensWithin(now, unit) || (foe && (!isSoldier(*foe) || isPinned(*foe)))) continue;
        const double worth = (1.0 + sighting.shots) / (1 + gap(sighting, unit) / IN_THE_OPEN) * (foe ? 1 : .5);
        if (worth <= most || whyNoSuppression(now.battle, unit, weapon, sighting) != Refusal::Allowed) continue;
        most = worth;
        best = sighting;
    }
    return best;
}

Point groundToWatch(const Situation& now, const Unit& unit) {
    constexpr double TWICE = .3; // what ground is still worth that somebody else watches already
    const Battle& battle = now.battle;
    const double ahead = unit.side ? math::HALF_TURN : 0; // towards the other end of the map
    const auto worthOf = [&](Point at) {
        if (!isPoint(at) || !clear(battle, unit, eyeOf(unit), at, 1)) return 0.0;
        const bool isWatchedToo = std::ranges::any_of(battle.units, [&](const Unit& other) { return other.side == unit.side && &other != &unit && covers(other, at) && hasLine(battle, other, at); });
        return isWatchedToo ? TWICE : 1.0;
    };
    Point best = unit;
    double most = -1;
    for (const double turn : {0.0, .4, -.4, .8, -.8, 1.2, -1.2}) {
        const Point direction = facing(0, 1, ahead + turn);
        double worth = 0;
        for (const double distance : {30, 60, 90, 120, 150, 180}) worth += worthOf({unit.x + direction.x * distance, unit.z + direction.z * distance});
        if (worth <= most) continue;
        most = worth;
        best = {std::clamp(unit.x + direction.x * 100, 1.0, MW - 1), std::clamp(unit.z + direction.z * 100, 1.0, MH - 1)};
    }
    return best;
}

} // namespace kombat
