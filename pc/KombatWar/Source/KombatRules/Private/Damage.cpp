// What a hit does to a vehicle, by the rules of the PC version. Strength in points is only one part of it: a round that
// gets inside may set off the ammunition, break something, or strike somebody, and one that does not can still smash the
// sights or a track. docs/PC_COMBAT.md names the sources.
#include "Rules.h"

namespace kombat {
namespace {

enum class EngineAt : std::uint8_t { Front, Rear };

/** What there is to hit inside a vehicle. */
struct Vitals {
    double ammunition = 0;  // chance that a shell or missile which gets inside from the side sets it off
    EngineAt engine{};
};

Vitals vitalsOf(KindId kind) {
    switch (kind) {
        case KindId::T90: return {.4, EngineAt::Rear};      // a ring of shells around the crew's feet, with some more kept outside
        case KindId::T64: return {.28, EngineAt::Rear};     // the same idea; blows up about half as often as a T-72 or T-90A
        case KindId::Bmd4: return {.4, EngineAt::Rear};     // 100 mm shells behind thin armour
        case KindId::Msta: return {.4, EngineAt::Rear};
        case KindId::Bohdana: return {.25, EngineAt::Front};
        case KindId::Gepard: return {.2, EngineAt::Rear};
        case KindId::Bradley: return {.15, EngineAt::Front};
        case KindId::Btr: return {.15, EngineAt::Rear};
        default: return {.1, EngineAt::Front};
    }
}

/** How likely a hit from each side is to reach the ammunition, and the engine at either end. */
struct Reach {
    double ammunition = 0, engineInFront = 0, engineBehind = 0;
};
Reach reachFrom(Plate plate) {
    switch (plate) {
        case Plate::Front: return {.7, .5, .05};
        case Plate::Side: return {1, .25, .25};
        case Plate::Rear: return {.7, .05, .65};
        case Plate::Roof: return {.8, .2, .25};
    }
    return {};
}

constexpr double TORN = .4;            // what thin armour adds to the chance that a big warhead blows a vehicle up
constexpr double SMALL_WARHEAD = .7;   // share of that chance for what a drone can carry
constexpr double IN_BURST = .3;        // for one round of a burst
constexpr double BULLET = .05;         // for a bullet
constexpr double GUN_BREAKS = .12;
constexpr double KILLED_BY_EXPLOSION = .85; // of everyone inside

// What hits do that stay outside.
constexpr double SIGHTS_IN_BURST = .12, SIGHTS_BY_SHELL = .3, SIGHTS_BY_HEAVY_BULLET = .04;
constexpr double TRACK_BY_SHELL = .12;

/** Reactive armour goes off once. It covers a side with many tiles, so the next hit may still meet a fresh one. */
constexpr double TILES_GONE = .4;

enum class Calibre : std::uint8_t { Bullet, Burst, Shell };
Calibre calibreOf(const Weapon& weapon) { return smallArmOf(weapon) ? Calibre::Bullet : weapon.shots > 1 ? Calibre::Burst : Calibre::Shell; }

double shareOf(const Weapon& weapon) {
    switch (calibreOf(weapon)) {
        case Calibre::Bullet: return BULLET;
        case Calibre::Burst: return IN_BURST;
        case Calibre::Shell: return weapon.suicide ? SMALL_WARHEAD : 1;
    }
    return 0;
}

bool roll(Battle& battle, double chance) { return chance > 0 && random(battle.rng) < chance; }

void breakDown(Battle& battle, Unit& unit, Fault fault, Action& action) {
    if (unit.faults[fault]) return;
    unit.faults[fault] = true;
    action.events.push_back(event::Broken{unit.id, fault});
    if (fault == Fault::Drive) startPanic(battle, unit, action); // poor crews do not stay in a vehicle that cannot get away
}

/** The ammunition goes off. The turret flies, and hardly anybody gets out. */
void blowUp(Battle& battle, Unit& unit, Action& action) {
    action.events.push_back(event::Exploded{unit.id, unit.kind, unit});
    killInside(battle, unit, KILLED_BY_EXPLOSION, action);
    unit.hp = 0;
    destroy(battle, unit, action);
}

/** Something hit hard, but did not get in. */
void rattle(Battle& battle, Unit& unit, const Weapon& weapon, Plate plate, Action& action) {
    const Calibre calibre = calibreOf(weapon);
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    const double sights = calibre == Calibre::Shell ? SIGHTS_BY_SHELL : calibre == Calibre::Burst ? SIGHTS_IN_BURST : bullet == SmallArm::HeavyMachineGun ? SIGHTS_BY_HEAVY_BULLET : 0;
    if (plate != Plate::Rear && roll(battle, sights)) breakDown(battle, unit, Fault::Sights, action);
    if (calibre == Calibre::Shell && plate != Plate::Roof && isOnField(battle, unit) && roll(battle, TRACK_BY_SHELL)) breakDown(battle, unit, Fault::Drive, action);
}

/** Something got in. */
void wreckInside(Battle& battle, Unit& unit, const Weapon& weapon, const Impact& impact, Action& action) {
    const Reach reach = reachFrom(impact.plate);
    const double share = shareOf(weapon) * harmThrough(unit, weapon, impact.plate);
    const double engine = (vitalsOf(unit.kind).engine == EngineAt::Front ? reach.engineInFront : reach.engineBehind) * share;
    if (roll(battle, engine)) breakDown(battle, unit, Fault::Drive, action);
    if (isOnField(battle, unit) && impact.plate != Plate::Rear && roll(battle, GUN_BREAKS * share)) breakDown(battle, unit, Fault::Gun, action);
    if (isOnField(battle, unit) && roll(battle, crewRisk(weapon, impact) * harmThrough(unit, weapon, impact.plate))) hurtInside(battle, unit, impact.plate, calibreOf(weapon) == Calibre::Shell, action);
}

} // namespace

const FaultText& detailsOf(Fault fault) {
    static constexpr EnumArray<Fault, FaultText> TEXTS = {{{
        {"Immobilised", "Its engine or a track is broken. It can still fire."},
        {"Blinded", "Its sights are smashed. It sees less and aims badly."},
        {"Gun out of action", "Its main weapon does not work any more."},
    }}};
    return TEXTS[fault];
}

double tilesOn(KindId kind, Plate plate) {
    const bool isCovered = plate == Plate::Front || plate == Plate::Side;
    if (!isCovered) return 0;
    return kind == KindId::T90 ? 14 : kind == KindId::T64 ? 10 : 0;
}

double blastChance(const Weapon& weapon, const Unit& target, const Impact& impact) {
    double chance = vitalsOf(target.kind).ammunition * reachFrom(impact.plate).ammunition;
    const bool isTorn = calibreOf(weapon) == Calibre::Shell && !weapon.dart && kindOf(target).armour.front < THIN_ARMOUR;
    if (isTorn) chance += TORN;
    if (weapon.dart && impact.armour < THIN_ARMOUR) chance *= .5; // straight through, and out on the other side
    return chance * shareOf(weapon) * harmThrough(target, weapon, impact.plate);
}

void strike(Battle& battle, Point from, const Weapon& weapon, Unit& victim, const Impact& impact, double damage, Action& action) {
    const Point at = victim;
    const bool isThrough = random(battle.rng) < pierceChance(weapon, victim, impact, gap(from, victim));
    const bool setsOffTiles = calibreOf(weapon) == Calibre::Shell && (impact.plate == Plate::Front || impact.plate == Plate::Side);
    if (setsOffTiles && roll(battle, TILES_GONE)) victim.bare[static_cast<std::size_t>(impact.plate)] = true;

    if (isThrough && roll(battle, blastChance(weapon, victim, impact))) return blowUp(battle, victim, action);
    const double done = smallArmOf(weapon) && !isThrough ? 0 : damage;
    if (done > 0) wound(battle, victim, done * spread(battle), action);
    if (!isThrough) action.events.push_back(event::Said{event::Note::Bounced, 0, at});
    if (!isOnField(battle, victim)) return;
    if (isThrough) wreckInside(battle, victim, weapon, impact, action);
    else rattle(battle, victim, weapon, impact.plate, action);
}

} // namespace kombat
