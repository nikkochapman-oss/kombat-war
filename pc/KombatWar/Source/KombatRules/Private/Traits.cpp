#include "Kombat/Traits.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double NEAR = 30, FAR = 100;   // metres
constexpr double PATIENT_AIM = 1.35;     // of a hunter who has kept still for a turn
constexpr double GUIDE_WITHIN = 15;      // metres between a pilot and whoever watches the picture with him

const EnumArray<SoldierTrait, TraitKind> DETAILS{{{
    {.name = "Calm under fire", .tip = "When the others throw themselves down, he turns round and fires back.", .instinct = Instinct::FireBack},
    {.name = "Range washout", .tip = "Never passed the long range. In a doorway there is nobody better.", .gift = {.near = 1.2}, .cost = {.far = .6}},
    {.name = "Range star", .tip = "Superb far away. Slow and stiff up close.", .gift = {.far = 1.3}, .cost = {.near = .75}},
    {.name = "Ox", .tip = "Carries anybody anywhere, at his own speed.", .gift = {.laden = 1.8, .carries = 1.4}, .cost = {.pace = .88}},
    {.name = "Runner", .tip = "Light and quick. Not made for carrying.", .gift = {.pace = 1.18}, .cost = {.laden = .7, .carries = .85}},
    {.name = "Eagle eyes", .tip = "Picks people and vehicles out of a grainy drone picture. Always looks into the distance."},
    {.name = "Legend on the sticks", .tip = "Flies as if the drone were part of him. Everything else is far away.", .cost = {.view = .7}},
    {.name = "Ear for drones", .tip = "Hears an attack drone before anybody else does, and hears one in every motorcycle too.", .gift = {.hears = 2}, .cost = {.shock = 1.15}},
    {.name = "Old hand", .tip = "Here since 2022, when it was guns that you listened for, and the sky was still empty.", .gift = {.shock = .65}, .cost = {.fromAbove = 1.15, .hears = .8}},
    {.name = "Tourniquet", .tip = "Has stopped more bleeding than some medics. Looks to his friends first and to the enemy second.", .cost = {.watching = .8}},
    {.name = "Drag him", .tip = "Has never left anybody lying, and cannot bear to see it.", .gift = {.laden = 1.4}, .cost = {.grief = 1.5}},
    {.name = "Hunter", .tip = "Waits, and waits, and then fires once.", .cost = {.moving = .9}},
    {.name = "Field engineer", .tip = "Has a spade in his hand before anybody has said a word. Drags his tools everywhere.", .gift = {.digs = 1.6}, .cost = {.carries = .9}},
    {.name = "Mule", .tip = "There is always something for somebody else in his bag, and the bag sticks up out of every ditch.", .gift = {.carries = 1.25}, .cost = {.exposed = 1.1}},
    {.name = "Quick hands", .tip = "Can change a magazine in the dark, asleep. Pulls the trigger just as quickly.", .gift = {.fumbles = .5}, .cost = {.far = .85}},
    {.name = "Forward observer", .tip = "Thinks in grid squares. Whoever stands right in front of him has to wait.", .gift = {.observes = 1.8}, .cost = {.near = .85}},
    {.name = "Clear voice", .tip = "Three words on the radio, and everybody knows. Has one ear on the handset even in his sleep.", .gift = {.observes = 1.15}, .cost = {.view = .8}},
    {.name = "Mortar man", .tip = "Feels the range in his arms. The tube has taken some of his hearing.", .cost = {.nose = .75, .hears = .75}},
    {.name = "Jumpy", .tip = "Fires at shadows. Sleeps badly, hears everything.", .gift = {.nose = 1.4, .hears = 1.3}, .instinct = Instinct::FireWildly},
    {.name = "Hothead", .tip = "Quick to anger, and bad at waiting.", .gift = {.near = 1.1}, .cost = {.watching = .7}, .instinct = Instinct::StayUp},
    {.name = "Reckless", .tip = "Thinks about danger afterwards.", .gift = {.grief = -2, .rushed = .4}, .cost = {.exposed = 1.2}, .instinct = Instinct::StayUp},
    {.name = "Freezes", .tip = "When it gets loud, he goes quiet and does not move. When it is quiet, nobody keeps a better watch.", .gift = {.watching = 1.2}, .instinct = Instinct::Freeze},
    {.name = "Glass jaw", .tip = "Goes down from wounds that others walk off, and gets up again in hospital.", .gift = {.deadly = .5}, .cost = {.light = .5}},
    {.name = "Tunnel vision", .tip = "Sees what is in front of him, and nothing else.", .gift = {.near = 1.1, .far = 1.1}, .cost = {.view = .4}},
    {.name = "Lone wolf", .tip = "Never needed anybody to tell him what to do, and does not like it either.", .cost = {.listens = .3}},
    {.name = "Leads from the front", .tip = "Is always the first round the corner, and the others follow.", .cost = {.exposed = 1.15}, .leading = {.isLeading = true, .near = {.recovery = 1.6}}},
    {.name = "Steady voice", .tip = "Sounds the same on the radio whatever is happening. Has the handset in his hand more often than the rifle.", .cost = {.near = .85, .far = .85}, .leading = {.isLeading = true, .near = {.shock = .8}, .byRadio = {.shock = .8}}},
    {.name = "Knows his people", .tip = "Knows who needs a word and who needs a shove, and what each of them leaves behind.", .cost = {.grief = 1.5}, .leading = {.isLeading = true, .grip = .3}},
    {.name = "Hard but fair", .tip = "Nobody likes him in the first week. Nobody wants another one later.", .leading = {.isLeading = true, .near = {.grief = .4}, .byRadio = {.grief = .7}, .grip = -.1}},
}}};

constexpr Effects ON_HIS_OWN = {.shock = .6};                                                          // a lone wolf without a leader beside him
constexpr Effects WILD = {.near = 1.15, .far = 1.1, .exposed = 1.2, .shock = .2, .grief = 0, .rushed = 0}; // somebody off the leash

ServiceRecord* recordOf(Battle& battle, const Unit& unit) { return isOurs(unit) && isSoldier(unit) ? const_cast<ServiceRecord*>(serviceOf(battle, *unit.uid)) : nullptr; }

} // namespace

const TraitKind& detailsOf(SoldierTrait trait) { return DETAILS[trait]; }

Effects Effects::operator*(const Effects& other) const {
    static_assert(sizeof(Effects) == 22 * sizeof(double), "a new effect has to be multiplied here as well");
    return {pace * other.pace, laden * other.laden, near * other.near, far * other.far, moving * other.moving, watching * other.watching, exposed * other.exposed, fromAbove * other.fromAbove,
        shock * other.shock, grief * other.grief, recovery * other.recovery, rushed * other.rushed, view * other.view, nose * other.nose, hears * other.hears, light * other.light, deadly * other.deadly, digs * other.digs, observes * other.observes, carries * other.carries, fumbles * other.fumbles, listens * other.listens};
}

std::vector<SoldierTrait> traitsIn(const Traits& traits) {
    std::vector<SoldierTrait> list;
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        if (traits.values[i]) list.push_back(static_cast<SoldierTrait>(i));
    }
    return list;
}

bool has(const Unit& unit, SoldierTrait trait) { return unit.traits[trait]; }

bool isAtMercyOf(const Unit& unit, SoldierTrait trait) { return has(unit, trait) && !isInHand(unit); }

namespace {

/** A good leader takes away some of what a trait costs, never what it gives. */
double factorOf(const Unit& unit, double Effects::* which, double grip) {
    double factor = 1;
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        const auto trait = static_cast<SoldierTrait>(i);
        if (has(unit, trait)) factor *= DETAILS[trait].gift.*which * std::lerp(DETAILS[trait].cost.*which, 1, grip);
    }
    return factor;
}

} // namespace

double ownFactor(const Unit& unit, double Effects::* which) { return factorOf(unit, which, 0); }

double traitFactor(const Unit& unit, double Effects::* which) {
    if (!isSoldier(unit)) return 1;
    const bool isInHisElement = has(unit, SoldierTrait::LoneWolf) && !unit.guidance.isNear;
    return factorOf(unit, which, unit.guidance.grip) * unit.guidance.help.*which * (isInHisElement ? ON_HIS_OWN.*which : 1) * (isOffTheLeash(unit) ? WILD.*which : 1);
}

double knackOf(const Unit& unit, double distance) {
    if (!isSoldier(unit)) return 1;
    const double share = std::clamp((distance - NEAR) / (FAR - NEAR), 0.0, 1.0);
    const double aim = std::lerp(traitFactor(unit, &Effects::near), traitFactor(unit, &Effects::far), share);
    if (unit.moved) return aim * traitFactor(unit, &Effects::moving);
    return aim * (has(unit, SoldierTrait::Hunter) && unit.hasWaited ? PATIENT_AIM : 1);
}

bool isGuided(const std::list<Unit>& units, const Unit& drone) {
    const auto pilot = std::ranges::find(units, drone.pilot, &Unit::id);
    return drone.pilot && pilot != units.end() && std::ranges::any_of(units, [&](const Unit& unit) {
        return unit.id != pilot->id && unit.side == pilot->side && has(unit, SoldierTrait::EagleEyes) && isSoldier(unit) && !isPinned(unit) && gap(unit, *pilot) < GUIDE_WITHIN;
    });
}

// ── The record ──

const ServiceRecord* serviceOf(const Battle& battle, int uid) {
    const auto record = std::ranges::find(battle.service, uid, &ServiceRecord::uid);
    return record == battle.service.end() ? nullptr : &*record;
}

void enlist(Battle& battle) {
    for (const Unit& unit : battle.units) {
        if (isOurs(unit) && isSoldier(unit)) battle.service.push_back({.uid = *unit.uid});
    }
}

void note(Battle& battle, const Unit& unit, int ServiceRecord::* what) {
    if (ServiceRecord* record = recordOf(battle, unit)) (record->*what)++;
}

void noteWalk(Battle& battle, const Unit& unit, double metres) {
    if (ServiceRecord* record = recordOf(battle, unit)) record->metres += metres;
}

void noteKill(Battle& battle, Unit& unit, const Unit& foe) {
    if (foe.isParked) return; // nobody was in it
    rememberCover(battle, unit, foe);
    Unit* pilot = findUnit(battle, unit.pilot); // a drone's success is its pilot's
    (pilot ? *pilot : unit).kills++;
    if (kindOf(foe).air) return note(battle, unit, &ServiceRecord::dronesDowned);
    if (pilot) return note(battle, *pilot, &ServiceRecord::droneKills);
    note(battle, unit, &ServiceRecord::kills);
    if (gap(unit, foe) <= NEAR) note(battle, unit, &ServiceRecord::killsNear);
    if (gap(unit, foe) >= FAR) note(battle, unit, &ServiceRecord::killsFar);
}

} // namespace kombat
