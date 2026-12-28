#include "Kombat/Kit.h"
#include "Kombat/Weather.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double SHREDDED = 1.5;       // how much more a burst does inside a light vehicle
constexpr double SPLINTER_RISK = .35; // chance that splinters which come through armour strike somebody
constexpr double DEFT = 1.15, EVASIVE = .6; // a legend on the sticks: his aim, and how easily his drone is hit
constexpr double UNGUIDED_SCATTER = 28; // metres that a guided shell lands off the mark when its guide fails, like any other shell of its gun
constexpr double UNTRAINED = .7;       // share of his aim that is left to somebody with a weapon of another trade
constexpr double GUIDED = 1.1;         // aim of a drone when a second pair of eyes watches the picture

// ── May it fire? ──

/** Only machine guns, quick guns and anti-air weapons can hit something as small as a drone. */
bool canHitDrones(const Weapon& weapon) { return weapon.antiAir || (!weapon.suicide && !weapon.arc && (weapon.icon == WeaponIcon::Mg || weapon.shots != 1)); }

/** What only matters for a shot at a unit. */
Refusal whyNotAtUnit(const Battle& battle, const Unit& unit, const Weapon& weapon, const Unit& target, const Known* known) {
    if (target.side == unit.side && !weapon.clouds) return Refusal::OwnUnit;
    if (target.hasGivenUp) return Refusal::HasGivenUp;
    if (!sees(battle, unit.side, target, known)) return Refusal::NotInSight;
    if (weapon.clouds) return Refusal::Allowed;
    if (const Refusal mismatch = whyNoMatch(weapon, kindOf(target)); mismatch != Refusal::Allowed) return mismatch;
    return kindOf(target).air && !weapon.antiAir && gap(unit, target) > DRONE_REACH ? Refusal::TooFarToHitDrone : Refusal::Allowed;
}

Refusal whyNoShotKnowing(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target, const Known* known) {
    const double distance = gap(unit, target);
    if (!target.unit && !isPoint(target)) return Refusal::OffTheMap;
    if (distance > weapon.range + .5) return Refusal::OutOfRange;
    if (distance < weapon.min) return Refusal::TooClose;
    if (!target.unit && !weapon.area) return Refusal::NeedsTarget;
    if (target.unit) {
        if (const Refusal refusal = whyNotAtUnit(battle, unit, weapon, *target.unit, known); refusal != Refusal::Allowed) return refusal;
    }
    return weapon.need == Need::Los && !hasLine(battle, unit, target) ? Refusal::LineBlocked : Refusal::Allowed;
}

// ── Chance to hit ──

/** Share of its damage that a hit does through armour. Far too weak a hit just bounces. */
double bite(double pen, double armour) { return pen <= armour * .7 ? .04 : std::clamp(.35 + (pen - armour) / 60, .1, 1.0); }

/** A spotter drone of this side that watches a unit or a point, and so corrects artillery fire on it. */
const Unit* correctorOf(const Battle& battle, int side, const Target& target) {
    const auto drone = std::ranges::find_if(battle.units, [&](const Unit& unit) {
        const UnitKind& kind = kindOf(unit);
        return unit.side == side && kind.high && gap(unit, target) <= viewOf(battle, unit) && clear(battle, unit, kind.eye, target, target.unit ? bodyHeight(kindOf(*target.unit)) : 1);
    });
    return drone == battle.units.end() ? nullptr : &*drone;
}

// ── Blast ──

/** What is fired straight at a dugout, or flown at somebody in it, comes in through the entrance. The rest strikes the roof. */
bool comesIn(const Weapon& weapon, bool hitsUnit) { return weapon.need == Need::Los || (weapon.suicide && hitsUnit); }

/** Share of a blast that gets from one point to another: most of it stops at a building. */
double pastWalls(const Map& map, Point from, Point to) {
    const double steps = std::ceil(gap(to, from) / 3);
    for (double i = 1; i < steps; i++) {
        if (map.kindAt({from.x + (to.x - from.x) * i / steps, from.z + (to.z - from.z) * i / steps}) == Ground::House) return WALL_LEAK;
    }
    return 1;
}

bool isInBlast(const Weapon& weapon, Point at, const Unit& target) { return (!kindOf(target).air || weapon.airburst) && gap(at, target) <= weapon.blast->light + SQUAD_REACH; }

/** What a blast does to a soldier. `cameIn`: through the entrance of a dugout, and not onto its roof. */
double blastOnMan(const Field& field, const Weapon& weapon, Point at, bool cameIn, const Unit& squad, const Soldier& man) {
    if (man.hp <= 0) return 0;
    const Map& map = field.map;
    const Point spot = spotOf(squad, man);
    const double stopped = std::max(manCover(map, spot, weapon.airburst) * .85, stopsBlast(field, spot, squad.posture, at, weapon.airburst, cameIn));
    return 100 * ringDamage(*weapon.blast, gap(spot, at)) * pastWalls(map, at, spot) * (1 - stopped) * splintersOn(squad);
}

/** What a blast does to the hull of a vehicle or drone. */
double blastOnHull(const Map& map, RuleSet rules, const Weapon& weapon, Point at, const Unit& target) {
    const UnitKind& kind = kindOf(target);
    if (rules == RuleSet::Pc && weapon.pen <= kind.armour.roof) return 0; // the roof is the thinnest
    const double lethal = weapon.blast->lethal, strength = ringDamage(*weapon.blast, std::max(0.0, gap(at, target) - kind.size * .6));
    return strength == 0 ? 0 : strength * lethal * 3.2 * bite(lethal * 1.6, kind.armour.roof) * pastWalls(map, at, target);
}

// ── What a shot would do ──

/** A dart passes straight through thin armour and wrecks less inside. */
double hullDamage(const Weapon& weapon, const Unit& target, const Impact& impact) {
    return weapon.dmg * bite(weapon.pen, impact.armour) * (weapon.dart && impact.armour < 20 ? .7 : 1) * harmThrough(target, weapon, impact.plate);
}

/** By the rules of the PC version, what stays outside the armour does the hull no harm, and a burst that gets into a light vehicle shreds it. */
double weighed(const Weapon& weapon, const Impact& impact, double damage) {
    if (smallArmOf(weapon)) return damage;
    if (weapon.pen <= impact.armour * .7) return 0;
    const bool isShredded = weapon.shots > 1 && impact.armour < THIN_ARMOUR && weapon.pen > impact.armour;
    return damage * (isShredded ? SHREDDED : 1);
}

/** Rounds in one attack. In a squad only the men with a clear line fire. */
int roundsOf(const Weapon& weapon, std::size_t shooters) { return weapon.perMan > 0 ? static_cast<int>(math::round(static_cast<double>(shooters) * weapon.perMan)) : weapon.shots; }

/** Soldiers a blast is expected to put down. */
double expectedFallen(const Field& field, const Weapon& weapon, Point at, bool cameIn, const Unit& squad) {
    double sum = 0;
    for (const Soldier& man : squad.men) {
        if (man.hp > 0) sum += std::min(1.0, blastOnMan(field, weapon, at, cameIn, squad, man) / man.hp);
    }
    return sum;
}

void expectBlast(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& at, const Known* known, Expected& expected) {
    const bool isComingIn = comesIn(weapon, at.unit != nullptr);
    for (const Unit& other : battle.units) {
        if (other.hasGivenUp || !sees(battle, unit.side, other, known) || (&other == &unit && weapon.suicide) || !isInBlast(weapon, at, other)) continue;
        const double amount = other.men.empty() ? blastOnHull(*battle.map, battle.rules, weapon, at, other) : expectedFallen(battle, weapon, at, isComingIn, other);
        if (amount > .15) (other.side == unit.side ? expected.own : expected.foes).push_back({&other, other.men.empty() ? math::round(amount) : amount});
    }
}

/** Id of the nearest teammate who sees the target, if the firing unit does not see it itself. */
std::optional<int> spotterFor(const Battle& battle, const Unit& unit, const Target& target) {
    if (!target.unit || target.unit->side == unit.side) return std::nullopt;
    const std::vector<const Unit*> spotters = spottersOf(battle, unit.side, *target.unit);
    return spotters.empty() || std::ranges::find(spotters, &unit) != spotters.end() ? std::nullopt : std::optional(spotters[0]->id);
}

// ── Firing ──

/** A unit that fires, for the time of one order. */
struct Attack {
    Battle& battle;
    const Unit& unit;
    const Weapon& weapon;
    Target target;
    double chance; // to hit
    double lost;   // to be lost on the way, if it does not hit. Only drones are
    double trust;  // share of its precision that a guided shell keeps
    event::Shot shot; // what every round has in common, for the view

    /** The unit fired at, or null for the ground. */
    Unit* victim() const { return target.unit ? findUnit(battle, target.unit->id) : nullptr; }
    void show(Action& action, Point at, bool hit) const {
        event::Shot landed = shot;
        landed.at = at;
        landed.hit = hit;
        action.events.push_back(std::move(landed));
    }
};

Outcome laySmoke(Battle& battle, const Unit& unit, const Weapon& weapon, Point target) {
    Outcome outcome;
    for (const Point spot : cloudSpots(unit, weapon, target)) {
        battle.smokes.push_back({spot, weapon.cloudR, SMOKE_ROUNDS});
        outcome.events.push_back(event::Smoke{unit.id, unit, spot, weapon.cloudR, weapon.arc});
    }
    return outcome;
}

/** One bullet at a squad: it picks a soldier in view, and a hit usually puts him down. */
void fireAtSoldier(const Attack& attack, Unit& squad, const std::vector<std::size_t>& inView, Action& action) {
    std::uint32_t& rng = attack.battle.rng;
    const bool hit = random(rng) < attack.chance;
    const std::size_t man = inView[static_cast<std::size_t>(random(rng) * static_cast<double>(inView.size()))];
    Point at = spotOf(squad, squad.men[man]);
    if (!hit) {
        at.x += random(rng) * 10 - 5;
        at.z += random(rng) * 10 - 5;
    }
    attack.show(action, at, hit);
    if (isSoldier(squad)) {
        pressByRound(squad);
        if (hit) injure(attack.battle, squad, attack.weapon, action);
        return;
    }
    if (hit) wound(attack.battle, squad, 70 + random(rng) * 70, action, man);
}

/** Where a round lands: on the mark, or some way off after a miss or from a weapon that scatters. */
Point landing(const Attack& attack, bool hit) {
    const auto& [battle, unit, weapon, target, chance, lost, trust, shot] = attack;
    if (hit && (target.unit || weapon.scatter == 0)) return target;
    const double share = hit && weapon.flat ? .3 : .35 + random(battle.rng) * .65, steadied = weapon.arc && !weapon.flat && correctorOf(battle, unit.side, target) ? CORRECTED : 1;
    const double scatter = weapon.homing == Homing::None ? weapon.scatter : std::lerp(UNGUIDED_SCATTER, weapon.scatter, trust);
    const double off = (scatter > 0 ? scatter : 9) * share * steadied, angle = random(battle.rng) * 7;
    return {target.x + math::cos(angle) * off, target.z + math::sin(angle) * off};
}

void hitHull(const Attack& attack, Unit& victim, Action& action) {
    const Impact impact = plateOf(attack.unit, victim, attack.weapon);
    const Point at = victim;
    const double damage = hullDamage(attack.weapon, victim, impact);
    if (attack.battle.rules == RuleSet::Pc) return strike(attack.battle, attack.unit, attack.weapon, victim, impact, weighed(attack.weapon, impact, damage), action);
    wound(attack.battle, victim, damage * spread(attack.battle), action);
    if (bite(attack.weapon.pen, impact.armour) < BOUNCE) action.events.push_back(event::Said{event::Note::Bounced, 0, at});
}

/** One shell, rocket, missile or diving drone. Returns false if the drone was lost on the way in. */
bool fireRound(Attack& attack, Action& action) {
    const auto& [battle, unit, weapon, target, chance, lost, trust, shot] = attack;
    const bool hit = random(battle.rng) < chance;
    const Point at = landing(attack, hit);
    if (weapon.suicide && !hit && random(battle.rng) < lost) {
        (battle.rules == RuleSet::Phone || pastGuns(battle, unit, target) < 1 ? attack.shot.shotDown : attack.shot.astray) = true;
        attack.show(action, {unit.x + (target.x - unit.x) * .8, unit.z + (target.z - unit.z) * .8}, false);
        return false;
    }
    attack.show(action, at, hit && target.unit);
    if (target.unit && !hit) action.events.push_back(event::Said{event::Note::Missed, 0, at});
    if (target.unit && hit && target.unit->men.empty()) hitHull(attack, *attack.victim(), action);
    if (weapon.blast) explode(battle, weapon, at, action, comesIn(weapon, target.unit && hit));
    return true;
}

/** Fires round after round, until the weapon stops or there is nothing left to fire at. */
void fireRounds(Attack& attack, Action& action) {
    const auto& [battle, unit, weapon, target, chance, lost, trust, shot] = attack;
    const std::vector<std::size_t> gunners = weapon.perMan > 0 ? shootersAt(battle, unit, target) : std::vector<std::size_t>{};
    const int rounds = roundsOf(weapon, gunners.size());
    attack.shot.quick = rounds > 2;
    for (int i = 0; i < rounds; i++) {
        if (target.unit && !isOnField(battle, *target.unit)) return;
        if (!gunners.empty()) attack.shot.by = gunners[static_cast<std::size_t>(i) % gunners.size()]; // for the picture
        if (target.unit && !target.unit->men.empty() && !weapon.blast) {
            const std::vector<std::size_t> inView = exposedMen(battle, unit, *target.unit);
            if (inView.empty()) return; // the rest are behind cover
            fireAtSoldier(attack, *attack.victim(), inView, action);
        } else if (!fireRound(attack, action)) return;
    }
}

/** Squads that have had enough lay down their arms and are off the field. */
void surrender(Battle& battle, Action& action) {
    std::vector<const Unit*> beaten;
    for (const Unit& unit : battle.units) {
        if (losesHeart(unit)) beaten.push_back(&unit);
    }
    for (const Unit* unit : beaten) {
        action.events.push_back(event::Surrendered{unit->id, unit->kind, unit->side, *unit, static_cast<int>(alive(*unit))});
        transfer(battle.units, *unit, action.gone);
    }
}

} // namespace

event::Shot shotOf(const Unit& unit, const Weapon& weapon, const Target& target) {
    event::Shot shot;
    shot.unit = unit.id;
    shot.kind = unit.kind;
    shot.weapon = weapon.id;
    shot.icon = weapon.icon;
    shot.from = unit;
    shot.atDrone = target.unit && kindOf(*target.unit).air;
    shot.arc = weapon.arc;
    shot.suicide = weapon.suicide;
    return shot;
}

Refusal whyNoWeapon(const Unit& unit, const Weapon& weapon) {
    if (weapon.called) return Refusal::IsCalled;
    if (unit.isUnarmed) return Refusal::IsUnarmed;
    if (unit.carrying && !weapon.clouds) return Refusal::HandsFull;
    if (const Refusal refusal = whyNoTime(unit, weapon); refusal != Refusal::Allowed) return refusal;
    if (weapon.ammo && !unit.ammo[weapon.id]) return Refusal::NoneLeft;
    if (!hasRounds(unit, weapon)) return unit.ammo[weapon.id] ? Refusal::HasToReload : Refusal::NoneLeft;
    if (unit.faults[Fault::Gun] && needsGun(weapon)) return Refusal::GunBroken;
    if (!unit.seats.empty() && !isManned(unit, stationOf(unit, weapon))) return Refusal::NobodyAtWeapon;
    if (weapon.still && unit.moved) return Refusal::HasMoved;
    return unit.left < weapon.setup ? Refusal::NoTimeToSetUp : Refusal::Allowed;
}

Refusal whyNoMatch(const Weapon& weapon, const UnitKind& kind) {
    if (!kind.air) return weapon.airOnly ? Refusal::OnlyHitsDrones : Refusal::Allowed;
    if (!canHitDrones(weapon)) return Refusal::CannotHitDrones;
    return kind.high && !weapon.antiAir ? Refusal::FliesTooHigh : Refusal::Allowed;
}

Refusal whyNoShot(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target) { return whyNoShotKnowing(battle, unit, weapon, target, nullptr); }

// ── Cover and armour ──

/** For a squad it is the average over `men`, or over everyone standing. */
double coverOf(const Map& map, const Unit& unit, bool airburst, const std::vector<std::size_t>* men) {
    const UnitKind& kind = kindOf(unit);
    if (kind.air) return 0;
    if (!kind.inf) return map.kindAt(unit) == Ground::Woods ? .2 : 0;
    double sum = 0;
    std::size_t count = 0;
    const auto add = [&](const Soldier& man) {
        sum += manCover(map, spotOf(unit, man), airburst);
        count++;
    };
    if (men) {
        for (const std::size_t man : *men) add(unit.men[man]);
    } else {
        for (const Soldier& man : unit.men) {
            if (man.hp > 0) add(man);
        }
    }
    return count ? sum / static_cast<double>(count) : 0;
}

double coverOf(const Map& map, const Unit& unit) { return coverOf(map, unit, false, nullptr); }

Impact plateOf(Point from, const Unit& target, const Weapon& weapon) {
    const Armour& armour = kindOf(target).armour;
    if (weapon.top || weapon.arc) return {armour.roof, Plate::Roof};
    using math::HALF_TURN;
    const double bearing = math::atan2(from.x - target.x, target.z - from.z);
    const double offNose = std::abs(std::fmod(std::fmod(bearing - target.face, 2 * HALF_TURN) + 3 * HALF_TURN, 2 * HALF_TURN) - HALF_TURN);
    Impact impact = offNose < FRONT_ARC ? Impact{armour.front, Plate::Front} : offNose < SIDE_ARC ? Impact{armour.side, Plate::Side} : Impact{armour.rear, Plate::Rear};
    impact.armour += bricksOn(target, impact.plate);
    if (target.bare[static_cast<std::size_t>(impact.plate)]) impact.armour -= tilesOn(target.kind, impact.plate) + bricksOn(target, impact.plate);
    return impact;
}

double hullHit(const Battle& battle, Point from, const Weapon& weapon, const Unit& target, const Impact& impact) {
    const double damage = hullDamage(weapon, target, impact);
    if (battle.rules == RuleSet::Phone) return damage;
    return smallArmOf(weapon) ? damage * pierceChance(weapon, target, impact, gap(from, target)) : weighed(weapon, impact, damage);
}

/** Does what flies itself to the target get there? Anything else always does, and so does everything by the rules of the phone game. */
double arrivalFor(const Battle& battle, const Unit& unit, const Weapon& weapon, Point target) {
    return weapon.suicide && battle.rules == RuleSet::Pc ? arrivalOf(battle, unit, target) : 1;
}

double hitChance(const Battle& battle, const Unit& unit, const Weapon& weapon, const Unit& target) {
    const UnitKind& kind = kindOf(target);
    const double falloff = weapon.flat ? 0 : weapon.falloff * detailsOf(battle.conditions.weather).drift * math::pow(gap(unit, target) / weapon.range, 1.6); // guided weapons keep their aim
    std::vector<std::size_t> inView;
    const bool isDirect = !target.men.empty() && weapon.need == Need::Los; // only those in view are shot at
    if (isDirect) inView = exposedMen(battle, unit, target);
    const double cover = isSoldier(target) ? coverFrom(battle, target, unit, target.posture) * (weapon.airburst ? .5 : 1) : coverOf(*battle.map, target, weapon.airburst, isDirect ? &inView : nullptr);
    double chance = weapon.acc * handsOf(unit) * steadinessOf(unit, weapon) * nerveOf(unit) * exposureOf(target) * knackOf(unit, gap(unit, target)) * (1 - falloff) * (1 - cover * weapon.coverLeft * (weapon.flat ? .4 : 1));
    chance *= rankAt(target.skill).exposed * target.boost.exposed;
    if (kind.air) chance *= (weapon.airAim > 0 ? weapon.airAim : weapon.antiAir ? AIR_DEFENCE_AIM : DRONE_AIM) * (has(target, SoldierTrait::SticksLegend) ? EVASIVE : 1);
    if (weapon.arc && !weapon.flat && correctorOf(battle, unit.side, target)) chance *= 1.4;
    if (kind.inf && weapon.shots == 1 && !weapon.blast && !smallArmOf(weapon)) chance *= .5; // one dart against spread-out soldiers
    if (weapon.suicide) {
        const bool isLegend = has(unit, SoldierTrait::SticksLegend);
        chance *= (isLegend ? DEFT : 1) * (isGuided(battle.units, unit) ? GUIDED : 1) * traitFactor(target, &Effects::fromAbove);
        if (battle.rules == RuleSet::Phone) chance = pastGuns(battle, unit, target, chance);
    }
    if (isSoldier(unit) && !isTrainedOn(unit, weapon)) chance *= UNTRAINED;
    chance *= trustIn(battle, unit, weapon, target);
    return std::clamp(chance, kind.air ? .02 : .05, .95) * arrivalFor(battle, unit, weapon, target);
}

double ringDamage(const Rings& rings, double distance) {
    const auto [lethal, severe, light] = rings;
    if (distance <= lethal) return 1;
    if (distance <= severe) return 1 - (distance - lethal) / (severe - lethal) * .55;
    if (distance <= light) return .45 - (distance - severe) / (light - severe) * .37;
    return 0;
}

// ── The forecast ──

Expected expectedResult(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target, const Known* known) {
    Expected expected;
    expected.why = whyNoWeapon(unit, weapon);
    if (expected.why == Refusal::Allowed) expected.why = whyNoShotKnowing(battle, unit, weapon, target, known);
    if (weapon.clouds) return expected;
    if (target.unit) {
        const double p = hitChance(battle, unit, weapon, *target.unit);
        expected.p = p;
        if (!target.unit->men.empty() && weapon.need == Need::Los) expected.inView = exposedMen(battle, unit, *target.unit).size();
        if (weapon.perMan > 0) expected.shooters = shootersAt(battle, unit, target).size();
        if (!kindOf(*target.unit).inf) {
            const Impact impact = plateOf(unit, *target.unit, weapon);
            expected.plate = impact.plate;
            expected.dmg = std::min(target.unit->hp, math::round(hullHit(battle, unit, weapon, *target.unit, impact)));
            expected.shots = std::max(weapon.shots, 1);
            if (battle.rules == RuleSet::Pc && !target.unit->wounds.empty()) {
                const double through = expected.shots * p * pierceChance(weapon, *target.unit, impact, gap(unit, *target.unit));
                expected.kill = std::min(1.0, through * blastChance(weapon, *target.unit, impact));
                expected.inside = through * crewRisk(weapon, impact) * harmThrough(*target.unit, weapon, impact.plate);
            }
        } else if (!weapon.blast) {
            const int rounds = roundsOf(weapon, expected.shooters);
            expected.men = std::min(static_cast<double>(expected.inView), rounds * p * (weapon.shots == 1 ? 1 : .8)); // some hits only wound
        }
    }
    if (!target.unit && weapon.suicide && battle.rules == RuleSet::Pc) expected.p = arrivalOf(battle, unit, target);
    if (weapon.blast) expectBlast(battle, unit, weapon, target, known, expected);
    return expected;
}

Forecast forecast(const Battle& battle, const Unit& unit, const Weapon& weapon, const Target& target) {
    Forecast result{expectedResult(battle, unit, weapon, target, nullptr), spotterFor(battle, unit, target), {}, false};
    if (weapon.arc && weapon.scatter > 0 && !weapon.flat) {
        if (const Unit* corrector = correctorOf(battle, unit.side, target)) result.corrector = corrector->id;
    }
    result.guarded = weapon.suicide && std::ranges::any_of(battle.units, [&](const Unit& other) { return seen(battle, unit.side, other) && guardsAir(other, unit.side, target); });
    return result;
}

std::vector<Point> cloudSpots(Point from, const Weapon& weapon, Point target) {
    if (weapon.throwTo == 0) return {target};
    const double aim = math::atan2(target.x - from.x, from.z - target.z);
    std::vector<Point> spots;
    for (int i = 0; i < weapon.clouds; i++) { // a fan in front of the vehicle
        const double angle = aim + (i - (weapon.clouds - 1) / 2.0) * .55;
        spots.push_back({from.x + math::sin(angle) * weapon.throwTo, from.z - math::cos(angle) * weapon.throwTo});
    }
    return spots;
}

// ── Damage ──

void wound(Battle& battle, Unit& target, double amount, Action& action, std::size_t man) {
    if (target.men.empty()) {
        target.hp -= amount;
        action.events.push_back(event::Hurt{target.id, math::round(amount), target});
    } else {
        Soldier& soldier = target.men[man];
        if (soldier.hp <= 0) return;
        soldier.hp -= amount;
        if (soldier.hp <= 0) {
            fall(battle, target, man);
            action.events.push_back(event::Down{target.id, man, man < target.crew.size() ? target.crew[man] : ""});
        }
    }
    if (!alive(target) && isOnField(battle, target)) destroy(battle, target, action);
}

/** Does the other side see the place of somebody who has just fallen? */
bool isInEnemySight(const Battle& battle, const Unit& fallen) {
    Unit standing = fallen;
    for (Soldier& man : standing.men) man.hp = std::max(man.hp, 1.0); // the dead are not looked for
    return seen(battle, 1 - fallen.side, standing);
}

/** `adrift`: a drone that falls because nobody flies it any more. */
void destroy(Battle& battle, Unit& unit, Action& action, bool adrift) {
    if (kindOf(unit).air) leaveThread(battle, unit, unit);
    transfer(battle.units, unit, action.gone);
    const bool isVehicle = unit.men.empty();
    if (isVehicle) climbOut(battle, unit, action);
    if (!unit.riders.empty()) bailOut(battle, unit, action);
    if (isVehicle) abandon(battle, unit, action);
    if (isVehicle && !kindOf(unit).air) battle.wrecks.push_back({unit, unit.kind, unit.face});
    action.events.push_back(event::Dead{unit.id, unit.kind, unit.side, unit, adrift, isInEnemySight(battle, unit)});
    if (Unit* drone = droneOf(battle, unit)) destroy(battle, *drone, action, true);
}

void explode(Battle& battle, const Weapon& weapon, Point at, Action& action, bool cameIn) {
    const Map& map = *battle.map;
    const Rings& rings = *weapon.blast;
    action.events.push_back(event::Blast{at, rings, weapon.airburst});
    if (rings.lethal > 2) {
        battle.scars.push_back({at, rings.lethal * .55});
        if (battle.scars.size() > SCAR_LIMIT) battle.scars.erase(battle.scars.begin());
    }
    if (battle.rules == RuleSet::Pc) pressAround(battle, at, rings.light * 1.5);
    if (!cameIn) crushRoofs(battle, rings, at, action);
    std::vector<Unit*> inBlast; // before anybody is hurt, since a wreck lets out the squad inside
    for (Unit& unit : battle.units) {
        if (isInBlast(weapon, at, unit)) inBlast.push_back(&unit);
    }
    for (Unit* unit : inBlast) {
        if (unit->men.empty()) {
            const double damage = blastOnHull(map, battle.rules, weapon, at, *unit);
            if (damage >= 1) wound(battle, *unit, damage, action);
            const bool isRiddled = battle.rules == RuleSet::Pc && gap(at, *unit) < rings.lethal && splintersPierce(weapon, *unit);
            if (isRiddled && isOnField(battle, *unit) && random(battle.rng) < SPLINTER_RISK) hurtInside(battle, *unit, Plate::Side, false, action);
            continue;
        }
        for (std::size_t man = 0; man < unit->men.size(); man++) {
            const double damage = blastOnMan(battle, weapon, at, cameIn, *unit, unit->men[man]);
            if (damage > 1 && isSoldier(*unit)) injureByBlast(battle, *unit, damage, action);
            else if (damage > 1) wound(battle, *unit, damage >= 99 ? 100 : damage * spread(battle), action, man); // nobody in the open survives the lethal ring
        }
    }
}

// ── Firing ──

std::optional<Outcome> doFire(Battle& battle, Unit& unit, const Weapon& weapon, const Target& target) {
    if (battle.over || !isActive(battle, unit)) return std::nullopt;
    if (whyNoWeapon(unit, weapon) != Refusal::Allowed || whyNoShot(battle, unit, weapon, target) != Refusal::Allowed) return std::nullopt;
    order::Fire given{unit.id, weapon.id, Point(target), weapon.mode};
    if (target.unit) given.target = target.unit->id;
    battle.orders.push_back(given);
    const bool isAmbush = isAmbushing(battle, unit);
    spendTime(unit, weapon);
    unit.aim = math::atan2(target.x - unit.x, unit.z - target.z);
    spendRound(battle, unit, weapon);
    if (weapon.clouds) return laySmoke(battle, unit, weapon, target);
    Action action;
    const Point at = target, from = unit;
    shoot(battle, unit, weapon, target, 1, Occasion::OwnTurn, action);
    burnInside(battle, weapon, from, action);
    startle(battle, given.unit, at, isAmbush, action);
    checkVictory(battle);
    return Outcome{std::move(action.events)};
}

void shoot(Battle& battle, Unit& unit, const Weapon& weapon, const Target& target, double aim, Occasion occasion, Action& action) {
    Unit& marksman = marksmanOf(unit, weapon);
    note(battle, marksman, &ServiceRecord::shots);
    const std::size_t before = action.events.size();
    std::vector<const Unit*> foes;
    for (const Unit& other : battle.units) {
        if (other.side != unit.side) foes.push_back(&other);
    }
    const double arrival = arrivalFor(battle, unit, weapon, target), trust = trustIn(battle, unit, weapon, target);
    const bool isFendedOff = weapon.suicide && battle.rules == RuleSet::Pc && fendOff(battle, unit, target, action);
    const double chance = isFendedOff ? 0 : target.unit ? hitChance(battle, unit, weapon, *target.unit) * aim : arrival * trust;
    const double lost = battle.rules == RuleSet::Phone ? DOWNED : isFendedOff ? 1 : chance < 1 ? (1 - arrival) / (1 - chance) : 0;
    Attack attack{battle, unit, weapon, target, chance, lost, trust, shotOf(unit, weapon, target)};
    attack.shot.reaction = occasion != Occasion::OwnTurn;
    attack.shot.fromSector = occasion == Occasion::Sector;
    if (weapon.suicide) leaveThread(battle, unit, target);
    if (weapon.suicide) transfer(battle.units, unit, action.gone); // it is gone, hit or miss
    fireRounds(attack, action);
    surrender(battle, action);
    rememberScares(battle, marksman, action, before);

    for (const Unit* foe : foes) {
        if (!isOnField(battle, *foe)) noteKill(battle, marksman, *foe);
    }
}

} // namespace kombat
