#include "Rules.h"

#include <iterator>

#include "Kombat/Leaving.h"

namespace kombat {
namespace {

struct PostureNumbers {
    double eye = 0, body = 0;  // metres above the ground: what he sees from, and what others see of him
    double exposed = 1;        // factor on the chance to hit him
    double move = 1;
    double found = 0;          // metres within which he is found in the open, or 0 if he is in plain sight
    double splinters = 1;      // share of a blast's splinters that reach him: a 30 mm shell covers 110 square metres of standing people, 70 to 80 of people who lie down
};
constexpr EnumArray<Posture, PostureNumbers> POSTURES = {{{
    {1.6, 1.5, 1, 1, 0, 1},
    {1.1, 1, .78, .7, 170, .85},
    {.45, .4, .55, .3, 90, .7},
}}};

// Pressure runs from 0 to 100.
constexpr double PINNED = 80, FORGOTTEN = 25, KEPT = .65;
constexpr double BY_ROUND = 7, BY_HIT = 25, BY_FRIEND_DOWN = 15, BY_BLAST = 45;
constexpr double WORST_AIM = .55, WORST_MOVE = .7; // what full pressure takes away
constexpr double HURT_AIM = .2, HURT_MOVE = .3;    // and a light wound

constexpr double REACH = 5;              // metres to a casualty, or to the vehicle that he lies in
constexpr double LAY_HANDS = .5, SKILLED_HANDS = .9; // chance that somebody who is not a medic stops the bleeding
constexpr double FREEZING = 45;          // pressure that is too much for some
constexpr double CARRYING = .5;          // share of his pace that is left with somebody on his shoulders
constexpr double GUARDING = .7;          // and with a prisoner who has to walk in front of him
constexpr double SIDE_ROOM = 2.5;
constexpr double SOLID = .6;             // share of fire that a wall stops

/** Chances that a hit wounds lightly, seriously, or for good. What is left kills. */
struct Odds {
    double light = 0, serious = 0, crippling = 0;
};
constexpr Odds RIFLE_BULLET = {.48, .32, .08}, MACHINE_GUN = {.38, .36, .11}, HEAVY_BULLET = {.08, .3, .25};
constexpr double VEST = .5;               // share of the deadly wounds by splinters that a vest and a helmet leave deadly
constexpr Odds LETHAL_RING = {0, .15, .15}, SEVERE_RING = {.35, .38, .14}, LIGHT_RING = {.78, .18, .03};

Odds oddsOf(const Weapon& weapon) {
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    if (!bullet || bullet == SmallArm::HeavyMachineGun) return HEAVY_BULLET;
    return bullet == SmallArm::Rifle ? RIFLE_BULLET : MACHINE_GUN;
}

Severity rollSeverity(Battle& battle, const Odds& odds) {
    const double roll = random(battle.rng);
    if (roll < odds.light) return Severity::Light;
    if (roll < odds.light + odds.serious) return Severity::Serious;
    return roll < odds.light + odds.serious + odds.crippling ? Severity::Crippling : Severity::Deadly;
}

int roundsLeft(Severity severity) { return severity == Severity::Crippling ? 3 : 4; }

Casualty* casualtyOf(Battle& battle, int id) { return const_cast<Casualty*>(findCasualty(std::as_const(battle), id)); }

/** Turns some of the light wounds and some of the deadly ones into serious ones. */
Odds shifted(const Odds& usual, double light, double deadly) {
    const double stillLight = usual.light * light, stillDeadly = (1 - usual.light - usual.serious - usual.crippling) * deadly;
    return {stillLight, 1 - stillLight - usual.crippling - stillDeadly, usual.crippling};
}

void hurt(Battle& battle, Unit& unit, const Odds& usual, Action& action) {
    if (!isFighting(unit)) return;
    const Odds odds = shifted(usual, traitFactor(unit, &Effects::light), traitFactor(unit, &Effects::deadly));
    note(battle, unit, &ServiceRecord::wounds);
    Severity severity = rollSeverity(battle, odds);
    if (severity == Severity::Light && unit.isHurt) severity = Severity::Serious;
    if (severity != Severity::Light) return goDown(battle, unit, severity, action);
    unit.isHurt = true;
    unit.men[0].hp = 60;
    press(unit, BY_HIT);
    action.events.push_back(event::Grazed{unit.id});
}

/** The vehicle that he lies in, or null. */
const Unit* vehicleOf(const Battle& battle, const Casualty& casualty) {
    const Unit* carrier = findUnit(battle, casualty.carrier);
    return carrier && carrier->men.empty() ? carrier : nullptr;
}
double reachTo(const Battle& battle, const Casualty& casualty) {
    const Unit* vehicle = vehicleOf(battle, casualty);
    return REACH + (vehicle ? kindOf(*vehicle).size : 0);
}

/** Suppression is a long burst. */
Weapon inSuppression(const Weapon& weapon) {
    Weapon changed = weapon;
    changed.spends *= 2;
    return changed;
}

/** Does something solid stand here, big enough to hide behind? */
bool isSolidAt(const Map& map, Point at) {
    if (!isPoint(at)) return false;
    const Ground under = map.kindAt(at);
    return under == Ground::House || under == Ground::Obstacle;
}

} // namespace

bool isSoldier(const Unit& unit) { return kindOf(unit).men == 1; }
bool isOurs(const Unit& unit) { return unit.uid && !unit.isAllied; }
bool isMedic(const Unit& unit) { return !kindOf(unit).jobs.empty() && kindOf(unit).jobs[0] == "Medic"; }

void tell(Action& action, event::Aid::Kind what, const Casualty& casualty, int by) { action.events.push_back(event::Aid{what, casualty.id, by, casualty, casualty.name}); }

const PostureText& detailsOf(Posture posture) {
    static constexpr EnumArray<Posture, PostureText> TEXTS = {{{
        {"Stand", "Full movement. Easy to see and to hit."},
        {"Crouch", "A fifth harder to hit, 30% slower."},
        {"Lie down", "Almost half as easy to hit and hard to see, but he crawls."},
    }}};
    return TEXTS[posture];
}

// ── Posture ──

double eyeOf(const Unit& unit) { return isSoldier(unit) ? POSTURES[unit.posture].eye : kindOf(unit).eye; }
double bodyOf(const Unit& unit) { return isSoldier(unit) ? POSTURES[unit.posture].body : kindOf(unit).inf ? MAN_HEIGHT : bodyHeight(kindOf(unit)); }
double foundWithin(const Unit& unit) { return isSoldier(unit) && !unit.loud ? POSTURES[unit.posture].found : 0; }

double paceOf(const Unit& unit) {
    if (!isSoldier(unit)) return 1;
    const double shock = rankAt(unit.skill).shock;
    const double hurt = unit.isHurt ? 1 - std::min(.6, HURT_MOVE * shock) : 1, pressed = 1 - WORST_MOVE * traitFactor(unit, &Effects::rushed) * unit.pressure / 100;
    const double laden = unit.carrying ? CARRYING * traitFactor(unit, &Effects::laden) : unit.prisoners.empty() ? 1 : GUARDING;
    return POSTURES[unit.posture].move * hurt * pressed * laden * traitFactor(unit, &Effects::pace);
}

double nerveOf(const Unit& unit) {
    if (!isSoldier(unit)) return 1;
    return (1 - WORST_AIM * unit.pressure / 100) * (unit.isHurt ? 1 - std::min(.5, HURT_AIM * rankAt(unit.skill).shock) : 1);
}

double splintersOn(const Unit& unit) { return isSoldier(unit) ? POSTURES[unit.posture].splinters : 1; }

double exposureOf(const Unit& unit) { return isSoldier(unit) ? POSTURES[unit.posture].exposed * traitFactor(unit, &Effects::exposed) : 1; }

Refusal whyNoPosture(const Unit& unit, Posture posture) {
    if (!isSoldier(unit) || unit.posture == posture) return Refusal::NotNow;
    if (unit.carrying && posture == Posture::Prone) return Refusal::HandsFull;
    return canPay(unit, costOf(unit, Deed::Pose)) ? Refusal::Allowed : Refusal::NotEnoughTime;
}

std::optional<Outcome> doPose(Battle& battle, Unit& unit, Posture posture) {
    if (battle.over || !canOrder(battle, unit) || whyNoPosture(unit, posture) != Refusal::Allowed) return std::nullopt;
    const Known known = knownEnemies(battle, unit.side);
    unit.posture = posture;
    pay(unit, costOf(unit, Deed::Pose)); // and what is left of his time takes him less far, or further
    battle.orders.push_back(order::Pose{unit.id, posture});
    return Outcome{{event::Posed{unit.id}}, findsNewEnemy(battle, unit.side, known)};
}

// ── Cover ──

double coverFrom(const Field& field, Point at, Point from, Posture posture) {
    const Map& map = field.map;
    const double distance = gap(at, from), natural = std::max(map.kindAt(at) == Ground::Woods ? .35 : 0, stopsFire(field, at, posture));
    if (distance < 1 || natural >= SOLID) return natural;
    const double dx = (from.x - at.x) / distance, dz = (from.z - at.z) / distance;
    for (const double ahead : {1.5, 3.0, 4.5}) {
        for (const double aside : {0.0, -SIDE_ROOM, SIDE_ROOM}) {
            if (ahead < distance && isSolidAt(map, {at.x + dx * ahead - dz * aside, at.z + dz * ahead + dx * aside})) return aside == 0 ? SOLID : .5;
        }
    }
    return std::max(natural, manCover(map, at) * .5); // low things that do not block the way: a crater, a pile of logs
}

// ── Pressure ──

bool isPinned(const Unit& unit) { return unit.pressure >= PINNED; }
bool isFrozen(const Unit& unit) { return isAtMercyOf(unit, SoldierTrait::Freezes) && unit.pressure >= FREEZING; }

void press(Unit& unit, double amount) {
    if (isSoldier(unit)) unit.pressure = std::clamp(unit.pressure + amount * rankAt(unit.skill).shock * traitFactor(unit, &Effects::shock), 0.0, 100.0);
}

void pressByRound(Unit& unit) { press(unit, BY_ROUND); }

void pressAround(Battle& battle, Point at, double reach) {
    for (Unit& unit : battle.units) {
        if (const double distance = gap(unit, at); distance < reach) press(unit, BY_BLAST * (1 - distance / reach));
    }
}

void calmDown(Unit& unit) { unit.pressure = std::max(0.0, unit.pressure - FORGOTTEN * traitFactor(unit, &Effects::recovery)) * KEPT; }

Refusal whyNoSuppression(const Battle& battle, const Unit& unit, const Weapon& weapon, Point at) {
    if (!smallArmOf(weapon) || weapon.slot != WeaponSlot::Main || !isSoldier(unit)) return Refusal::NoMachineGun;
    if (const Refusal refusal = whyNoWeapon(unit, inSuppression(weapon)); refusal != Refusal::Allowed) return refusal;
    if (!isPoint(at)) return Refusal::OffTheMap;
    if (gap(unit, at) > weapon.range) return Refusal::OutOfRange;
    return hasLine(battle, unit, at) ? Refusal::Allowed : Refusal::LineBlocked;
}

std::optional<Outcome> doSuppress(Battle& battle, Unit& unit, const Weapon& weapon, Point at) {
    if (battle.over || !isActive(battle, unit) || whyNoSuppression(battle, unit, weapon, at) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Suppress{unit.id, weapon.id, at});
    const bool isAmbush = isAmbushing(battle, unit);
    spendTime(unit, weapon);
    unit.aim = math::atan2(at.x - unit.x, unit.z - at.z);
    spendRound(battle, unit, inSuppression(weapon));
    note(battle, unit, &ServiceRecord::shots);
    Action action;
    action.events.push_back(event::Suppressed{unit.id, weapon.id, at});
    std::vector<int> under;
    for (const Unit& other : battle.units) {
        if (other.side != unit.side && isSoldier(other) && isFighting(other) && gap(other, at) < SUPPRESSED_WITHIN) under.push_back(other.id);
    }
    const double weight = std::min(1.0, weapon.shots / 6.0); // a rifle does half of what a machine gun does
    for (const int id : under) {
        Unit* other = findUnit(battle, id);
        if (!other) continue;
        press(*other, 55 * weight);
        const bool isInView = hasLine(battle, unit, *other);
        if (isInView && random(battle.rng) < hitChance(battle, unit, weapon, *other) * weight) injure(battle, *other, weapon, action); // somebody is always unlucky
    }
    for (const Unit& foe : action.gone) noteKill(battle, unit, foe);
    startle(battle, unit.id, at, isAmbush, action);
    checkVictory(battle);
    return Outcome{std::move(action.events)};
}

// ── Wounds ──

void goDown(Battle& battle, Unit& unit, Severity severity, Action& action) {
    const std::string name = unit.crew.empty() ? "" : unit.crew[0];
    action.events.push_back(event::Down{unit.id, 0, name});
    letGo(battle, unit);
    lose(battle, unit, action);
    for (Unit& other : battle.units) {
        if (&other != &unit && other.side == unit.side && gap(other, unit) < 25) press(other, BY_FRIEND_DOWN * traitFactor(other, &Effects::grief));
    }
    if (severity != Severity::Deadly && isOurs(unit)) { // for everybody else it is enough that they are out of the fight
        battle.casualties.push_back({unit, unit.id, *unit.uid, unit.kind, name, severity, roundsLeft(severity), false, false, false, 0});
        tell(action, event::Aid::Down, battle.casualties.back());
        unit.men[0].hp = 0;
    } else {
        fall(battle, unit, 0);
    }
    destroy(battle, unit, action);
    guide(battle);
}

void injure(Battle& battle, Unit& unit, const Weapon& weapon, Action& action) {
    if (!isFighting(unit)) return;
    if (!plateStops(battle, unit, weapon)) return hurt(battle, unit, oddsOf(weapon), action);
    press(unit, BY_HIT);
    action.events.push_back(event::Stopped{unit.id});
}

void injureByBlast(Battle& battle, Unit& unit, double damage, Action& action) {
    if (random(battle.rng) * 60 > damage) return; // splinters are few further out
    if (damage >= 85) return hurt(battle, unit, LETHAL_RING, action);
    const Odds& odds = damage > 40 ? SEVERE_RING : LIGHT_RING;
    hurt(battle, unit, unit.gear[Item::Vest] ? shifted(odds, 1, VEST) : odds, action);
}

// ── Casualties ──

void die(Battle& battle, Casualty& casualty) {
    casualty.severity = Severity::Deadly;
    casualty.carrier = 0;
    battle.fallen.push_back({0, casualty.kind, casualty.name, kindOf(casualty.kind).jobs[0]});
}

const Casualty* findCasualty(const Battle& battle, int id) {
    const auto casualty = std::ranges::find(battle.casualties, id, &Casualty::id);
    return id == 0 || casualty == battle.casualties.end() ? nullptr : &*casualty;
}

Refusal whyNoTreatment(const Battle& battle, const Unit& unit, const Casualty& casualty) {
    if (!isSoldier(unit) || !isBleeding(casualty)) return Refusal::NotNow;
    if (!canPay(unit, costOf(unit, Deed::Treat))) return Refusal::NotEnoughTime;
    if (isFlying(battle, unit)) return Refusal::AlreadyFlying;
    return gap(unit, casualty) > reachTo(battle, casualty) ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doTreat(Battle& battle, Unit& unit, int id) {
    Casualty* casualty = casualtyOf(battle, id);
    if (battle.over || !casualty || !isActive(battle, unit) || whyNoTreatment(battle, unit, *casualty) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Treat{unit.id, id});
    pay(unit, costOf(unit, Deed::Treat));
    casualty->isStable = isMedic(unit) || random(battle.rng) < (has(unit, SoldierTrait::Tourniquet) ? SKILLED_HANDS : LAY_HANDS);
    if (casualty->isStable) {
        note(battle, unit, &ServiceRecord::treated);
        remember(battle, Shared::Treated, unit.uid.value_or(0), casualty->uid);
    } else {
        casualty->rounds++; // it helps a little
    }
    Action action;
    tell(action, casualty->isStable ? event::Aid::Treated : event::Aid::Failed, *casualty, unit.id);
    checkVictory(battle); // the first morning may have waited for it
    return Outcome{std::move(action.events)};
}

Refusal whyNoLift(const Battle& battle, const Unit& unit, const Casualty& casualty) {
    if (!isSoldier(unit) || unit.carrying || (casualty.carrier && !vehicleOf(battle, casualty)) || casualty.severity == Severity::Deadly || casualty.isSafe) return Refusal::NotNow;
    if (!unit.prisoners.empty()) return Refusal::HandsFull;
    if (!canPay(unit, costOf(unit, Deed::Lift))) return Refusal::NotEnoughTime;
    if (isFlying(battle, unit)) return Refusal::AlreadyFlying;
    return gap(unit, casualty) > reachTo(battle, casualty) ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doLift(Battle& battle, Unit& unit, int id) {
    Casualty* casualty = casualtyOf(battle, id);
    if (battle.over || !casualty || !isActive(battle, unit) || whyNoLift(battle, unit, *casualty) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Lift{unit.id, id});
    if (unit.posture == Posture::Prone) unit.posture = Posture::Crouch;
    unit.carrying = id;
    casualty->carrier = unit.id;
    casualty->isCollected = false;
    pay(unit, costOf(unit, Deed::Lift));
    waitForCompany(battle, unit); // he walks at half his pace from now on, if at all
    Action action;
    tell(action, event::Aid::Lifted, *casualty, unit.id);
    bringAlong(battle, unit, action);
    return Outcome{std::move(action.events)};
}

std::optional<Outcome> doSetDown(Battle& battle, Unit& unit) {
    Casualty* casualty = casualtyOf(battle, unit.carrying);
    if (battle.over || !casualty || !isActive(battle, unit)) return std::nullopt;
    battle.orders.push_back(order::SetDown{unit.id});
    letGo(battle, unit);
    Action action;
    tell(action, event::Aid::SetDown, *casualty, unit.id);
    return Outcome{std::move(action.events)};
}

void letGo(Battle& battle, Unit& unit) {
    if (Casualty* casualty = casualtyOf(battle, unit.carrying)) {
        casualty->carrier = 0;
        static_cast<Point&>(*casualty) = unit;
    }
    unit.carrying = 0;
    for (const int id : unit.prisoners) {
        if (Unit* prisoner = findUnit(battle, id)) static_cast<Point&>(*prisoner) = unit; // unless both sit in a vehicle
    }
    unit.prisoners.clear();
    waitForCompany(battle, unit); // he walks at his own pace again
}

void bringAlong(Battle& battle, Unit& unit, Action& action) {
    Casualty* casualty = casualtyOf(battle, unit.carrying);
    if (!casualty) return;
    casualty->x = unit.x;
    casualty->z = unit.z;
    if (!takeIn(battle, *casualty, action, unit.id)) return;
    noteRescue(battle, unit, *casualty);
    letGo(battle, unit);
}

void noteRescue(Battle& battle, const Unit& unit, const Casualty& casualty) {
    const Unit& bringer = bringerOf(unit);
    note(battle, bringer, &ServiceRecord::broughtIn);
    remember(battle, Shared::BroughtIn, bringer.uid.value_or(0), casualty.uid);
}

bool isBleeding(const Casualty& casualty) { return !casualty.isStable && !casualty.isSafe && casualty.severity != Severity::Deadly; }

void bleed(Battle& battle, Outcome& outcome) {
    Action action;
    for (Casualty& casualty : battle.casualties) {
        if (!isBleeding(casualty) || --casualty.rounds > 0) continue;
        for (Unit& unit : battle.units) {
            if (unit.carrying == casualty.id) unit.carrying = 0;
        }
        die(battle, casualty);
        tell(action, event::Aid::Died, casualty);
    }
    std::ranges::move(action.events, std::back_inserter(outcome.events));
}

const Unit* findPerson(const Battle& battle, int uid) {
    for (const std::list<Unit>* units : {&battle.units, &battle.away}) {
        for (const Unit& unit : *units) {
            if (unit.uid == uid) return &unit;
            const auto rider = std::ranges::find_if(unit.riders, [&](const Unit& other) { return other.uid == uid; });
            if (rider != unit.riders.end()) return &*rider;
        }
    }
    return nullptr;
}

/** Whoever gets away takes along everybody whose bleeding was stopped, but not those whom they came for: they have to be fetched. */
bool isBroughtAlong(const Battle& battle, const Casualty& casualty) {
    const auto isOneOfUs = [](const Unit& unit) { return isOurs(unit) || std::ranges::any_of(unit.riders, isOurs); };
    return casualty.isStable && !isSought(battle, casualty) && (std::ranges::any_of(battle.away, isOneOfUs) || std::ranges::any_of(battle.units, isOneOfUs));
}

Fate fateOf(const Battle& battle, int uid) {
    if (const Unit* unit = findPerson(battle, uid)) return unit->isHurt ? Fate::LightWound : Fate::Unhurt;
    const auto casualty = std::ranges::find(battle.casualties, uid, &Casualty::uid);
    if (casualty == battle.casualties.end() || casualty->severity == Severity::Deadly) return Fate::Dead;
    const bool isLost = battle.over && (battle.over->winner != 0 || battle.over->why == Ending::Away) && !casualty->isSafe && !isBroughtAlong(battle, *casualty); // nobody can go back for him
    if (isLost) return Fate::Missing;
    return casualty->severity == Severity::Crippling ? Fate::Crippled : Fate::SeriousWound;
}

// ── The battlefield ──

Area areaOf(const Battle& battle) { return battle.plan && battle.plan->area ? *battle.plan->area : Area{0, 0, MW, MH}; }
bool isInArea(const Battle& battle, Point at) {
    const Area area = areaOf(battle);
    return at.x >= area.left && at.x <= area.right && at.z >= area.top && at.z <= area.bottom;
}

std::optional<Outcome> doCall(Battle& battle, Call call) {
    if (battle.over || battle.side != 0 || !isPoint(call.at)) return std::nullopt;
    battle.call = call;
    battle.orders.push_back(order::Call{call});
    return Outcome{};
}

} // namespace kombat
