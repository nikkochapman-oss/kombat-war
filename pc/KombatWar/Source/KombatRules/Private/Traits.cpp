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
    {.name = "Ox", .tip = "Carries anybody anywhere, at his own speed.", .gift = {.laden = 1.8}, .cost = {.pace = .88}},
    {.name = "Runner", .tip = "Light and quick. Not made for carrying.", .gift = {.pace = 1.18}, .cost = {.laden = .7}},
    {.name = "Eagle eyes", .tip = "Picks people and vehicles out of a grainy drone picture. Always looks into the distance."},
    {.name = "Legend on the sticks", .tip = "Flies as if the drone were part of him."},
    {.name = "Old hand", .tip = "Here since 2022, when it was guns that you listened for, and the sky was still empty.", .gift = {.shock = .65}, .cost = {.fromAbove = 1.15}},
    {.name = "Tourniquet", .tip = "Has stopped more bleeding than some medics."},
    {.name = "Drag him", .tip = "Has never left anybody lying.", .gift = {.laden = 1.4}},
    {.name = "Hunter", .tip = "Waits, and waits, and then fires once.", .cost = {.moving = .9}},
    {.name = "Jumpy", .tip = "Fires at shadows. Sleeps badly, hears everything.", .gift = {.nose = 1.4}, .instinct = Instinct::FireWildly},
    {.name = "Hothead", .tip = "Quick to anger, and bad at waiting.", .gift = {.near = 1.1}, .cost = {.watching = .7}, .instinct = Instinct::StayUp},
    {.name = "Reckless", .tip = "Thinks about danger afterwards.", .gift = {.grief = -2, .rushed = .4}, .cost = {.exposed = 1.2}, .instinct = Instinct::StayUp},
    {.name = "Freezes", .tip = "When it gets loud, he goes quiet and does not move.", .instinct = Instinct::Freeze},
    {.name = "Glass jaw", .tip = "Goes down from wounds that others walk off, and gets up again in hospital.", .gift = {.deadly = .5}, .cost = {.light = .5}},
    {.name = "Tunnel vision", .tip = "Sees what is in front of him, and nothing else.", .gift = {.near = 1.1, .far = 1.1}, .cost = {.view = .4}},
}}};

ServiceRecord* recordOf(Battle& battle, const Unit& unit) { return isOurs(unit) && isSoldier(unit) ? const_cast<ServiceRecord*>(serviceOf(battle, *unit.uid)) : nullptr; }

} // namespace

const TraitKind& detailsOf(SoldierTrait trait) { return DETAILS[trait]; }

bool has(const Unit& unit, SoldierTrait trait) { return unit.traits[trait]; }

double traitFactor(const Unit& unit, double Effects::* which) {
    double factor = 1;
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        const auto trait = static_cast<SoldierTrait>(i);
        if (has(unit, trait)) factor *= DETAILS[trait].gift.*which * DETAILS[trait].cost.*which;
    }
    return factor;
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
    Unit* pilot = findUnit(battle, unit.pilot); // a drone's success is its pilot's
    (pilot ? *pilot : unit).kills++;
    if (pilot) return note(battle, *pilot, &ServiceRecord::droneKills);
    note(battle, unit, &ServiceRecord::kills);
    if (gap(unit, foe) <= NEAR) note(battle, unit, &ServiceRecord::killsNear);
    if (gap(unit, foe) >= FAR) note(battle, unit, &ServiceRecord::killsFar);
}

} // namespace kombat
