#include "Kombat/Traits.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double NEAR = 30, FAR = 100;   // metres
constexpr double PATIENT_AIM = 1.35;     // of a hunter who has kept still for a turn
constexpr double GUIDE_WITHIN = 15;      // metres between a pilot and whoever watches the picture with him

const EnumArray<SoldierTrait, TraitKind> DETAILS{{{
    {.name = "Calm under fire", .tip = "When the team is fired at, he fires a burst back at once, in the enemy’s turn."},
    {.name = "Range washout", .tip = "As good as anyone up close, or better. Long shots go wide, and he cannot watch a sector far out.", .near = 1.2, .far = .6},
    {.name = "Range star", .tip = "Superb far away. Slow and stiff up close.", .near = .75, .far = 1.3},
    {.name = "Ox", .tip = "Carries a casualty almost as fast as he walks, but he walks slowly.", .pace = .88, .laden = 1.8},
    {.name = "Runner", .tip = "Gets further each turn, but not with a casualty on his shoulders.", .pace = 1.18, .laden = .7},
    {.name = "Eagle eyes", .tip = "Picks people and vehicles out of a grainy drone picture. Works beside a pilot, not at the controls."},
    {.name = "Legend on the sticks", .tip = "His drones hit more often and are harder to shoot down."},
    {.name = "Old hand", .tip = "Here since 2022. Fire close by puts less pressure on him.", .shock = .65},
    {.name = "Tourniquet", .tip = "Stops bleeding as fast as a medic, and nearly always."},
    {.name = "Drag him", .tip = "Picks up a casualty in no time and moves faster with him.", .laden = 1.4},
    {.name = "Hunter", .tip = "Deadly after a turn of keeping still and quiet."},
    {.name = "Jumpy", .tip = "Fires at the first thing that moves, however far away. Never holds his fire.", .isFlaw = true},
    {.name = "Hothead", .tip = "Runs on through fire and does not keep down. Will not hold a sector or his fire.", .isFlaw = true, .exposed = 1.2, .rushed = .4},
    {.name = "Freezes", .tip = "Heavy fire costs him half of his next turn, and he does not fire back.", .isFlaw = true},
    {.name = "Glass jaw", .tip = "Goes down from wounds that others walk off.", .isFlaw = true, .luck = .5},
    {.name = "Tunnel vision", .tip = "Does not notice what crosses from the side.", .isFlaw = true, .view = .4},
}}};

ServiceRecord* recordOf(Battle& battle, const Unit& unit) { return isOurs(unit) && isSoldier(unit) ? const_cast<ServiceRecord*>(serviceOf(battle, *unit.uid)) : nullptr; }

} // namespace

const TraitKind& detailsOf(SoldierTrait trait) { return DETAILS[trait]; }

bool has(const Unit& unit, SoldierTrait trait) { return unit.traits[trait]; }

double traitFactor(const Unit& unit, double TraitKind::* which) {
    double factor = 1;
    for (std::size_t i = 0; i < COUNT_OF<SoldierTrait>; i++) {
        const auto trait = static_cast<SoldierTrait>(i);
        if (has(unit, trait)) factor *= DETAILS[trait].*which;
    }
    return factor;
}

double knackOf(const Unit& unit, double distance) {
    if (!isSoldier(unit)) return 1;
    const double share = std::clamp((distance - NEAR) / (FAR - NEAR), 0.0, 1.0);
    const double aim = std::lerp(traitFactor(unit, &TraitKind::near), traitFactor(unit, &TraitKind::far), share);
    return aim * (has(unit, SoldierTrait::Hunter) && unit.hasWaited && !unit.moved ? PATIENT_AIM : 1);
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
