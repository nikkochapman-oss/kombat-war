#include "Kombat/Prisoners.h"

#include "Kombat/CollectionPoints.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double RIGHT_BESIDE = 1.5 * CELL; // metres between two people of whom one takes somebody over from the other, as in Kit.cpp
constexpr std::size_t MOST = 2;             // prisoners that one man can watch
constexpr double APART = 3;                 // metres between a prisoner and his guard, and between two of them
constexpr double FETCHED_WITHIN = 30;       // metres from which his own people come for him if nobody looks after him

/** Can he look after one more? */
Refusal whyNoGuard(const Battle& battle, const Unit& unit) {
    if (!isSoldier(unit) || !isFighting(unit) || isOffTheLeash(unit)) return Refusal::NotNow;
    if (unit.carrying || unit.prisoners.size() >= MOST) return Refusal::HandsFull;
    return isFlying(battle, unit) ? Refusal::AlreadyFlying : Refusal::Allowed;
}

void takeCharge(Battle& battle, Unit& unit, int prisoner) {
    unit.prisoners.push_back(prisoner);
    unit.sector.reset();
    waitForCompany(battle, unit); // from now on he walks at the prisoner's pace, if at all
}

/** The place so many metres before the end of a path, or its beginning if it is not that long. */
Point backAlong(const std::vector<Point>& path, double metres) {
    for (std::size_t i = path.size() - 1; i > 0; i--) {
        const Point to = path[i], from = path[i - 1];
        const double leg = gap(from, to);
        if (leg >= metres) return {to.x + (from.x - to.x) * metres / leg, to.z + (from.z - to.z) * metres / leg};
        metres -= leg;
    }
    return path.front();
}

/** Is the nearest armed man one of his own? */
bool isAmongHisOwn(const Battle& battle, const Unit& prisoner) {
    const Unit* nearest = nullptr;
    for (const Unit& unit : battle.units) {
        if (!isSoldier(unit) || !isFighting(unit) || gap(unit, prisoner) > FETCHED_WITHIN) continue;
        if (!nearest || gap(unit, prisoner) < gap(*nearest, prisoner)) nearest = &unit;
    }
    return nearest && nearest->side == prisoner.side;
}

} // namespace

const Unit* guardOf(const Battle& battle, const Unit& prisoner) {
    const auto guard = std::ranges::find_if(battle.units, [&](const Unit& unit) { return std::ranges::find(unit.prisoners, prisoner.id) != unit.prisoners.end(); });
    return guard == battle.units.end() ? nullptr : &*guard;
}

bool isHeld(const Battle& battle, const Unit& prisoner) {
    const auto holds = [&](const CollectionPoint& point) { return (point.isRear || !battle.over) && gap(point, prisoner) < COLLECTED_WITHIN; }; // a forward point is lost with the field
    return prisoner.hasGivenUp && prisoner.side != 0 && std::ranges::any_of(battle.collectionPoints, holds);
}

void giveUp(Battle& battle, Unit& unit, Action& action) {
    if (!isSoldier(unit) || unit.hasGivenUp) return;
    unit.hasGivenUp = true;
    unit.nature = static_cast<district::PrisonerNature>(random(battle.rng) * static_cast<double>(COUNT_OF<district::PrisonerNature>));
    unit.posture = Posture::Crouch;
    unit.loud = true; // he wants to be seen, and stays in plain sight from now on
    unit.sector.reset();
    unit.points = 0;
    unit.isJamming = false;
    letGo(battle, unit);
    if (Unit* drone = droneOf(battle, unit)) destroy(battle, *drone, action, true);
    action.events.push_back(event::GaveUp{unit.id});
    guide(battle);
    checkVictory(battle);
}

Refusal whyNoCapture(const Battle& battle, const Unit& unit, const Unit& prisoner) {
    if (!prisoner.hasGivenUp || prisoner.side == unit.side || guardOf(battle, prisoner)) return Refusal::NotNow;
    if (const Refusal refusal = whyNoGuard(battle, unit); refusal != Refusal::Allowed) return refusal;
    if (!canPay(unit, costOf(unit, Deed::Capture))) return Refusal::NotEnoughTime;
    return gap(unit, prisoner) > RIGHT_BESIDE ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doCapture(Battle& battle, Unit& unit, Unit& prisoner) {
    if (battle.over || !isActive(battle, unit) || whyNoCapture(battle, unit, prisoner) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Capture{unit.id, prisoner.id});
    pay(unit, costOf(unit, Deed::Capture));
    takeCharge(battle, unit, prisoner.id);
    prisoner.posture = Posture::Stand;
    return Outcome{{event::Captured{prisoner.id, unit.id}}};
}

Refusal whyNoPassingOn(const Battle& battle, const Unit& unit, const Unit& prisoner, const Unit& to) {
    if (guardOf(battle, prisoner) != &unit || to.id == unit.id || to.side != unit.side || to.isAllied != unit.isAllied) return Refusal::NotNow;
    if (const Refusal refusal = whyNoGuard(battle, to); refusal != Refusal::Allowed) return refusal;
    if (!canPay(unit, costOf(unit, Deed::PassOn))) return Refusal::NotEnoughTime;
    return gap(unit, to) > RIGHT_BESIDE ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doPassOn(Battle& battle, Unit& unit, Unit& prisoner, Unit& to) {
    if (battle.over || !isActive(battle, unit) || whyNoPassingOn(battle, unit, prisoner, to) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::PassOn{unit.id, prisoner.id, to.id});
    std::erase(unit.prisoners, prisoner.id);
    pay(unit, costOf(unit, Deed::PassOn));
    takeCharge(battle, to, prisoner.id);
    waitForCompany(battle, unit);
    return Outcome{{event::PassedOn{prisoner.id, unit.id, to.id}}};
}

std::optional<Outcome> doLeaveBe(Battle& battle, Unit& unit) {
    if (battle.over || !isActive(battle, unit) || unit.prisoners.empty()) return std::nullopt;
    battle.orders.push_back(order::LeaveBe{unit.id});
    unit.prisoners.clear();
    waitForCompany(battle, unit);
    return Outcome{};
}

void leadAlong(Battle& battle, Unit& guard, const std::vector<Point>& path, Action& action) {
    if (guard.prisoners.empty()) return;
    double behind = 0;
    for (const int id : std::vector<int>(guard.prisoners)) {
        Unit& prisoner = *findUnit(battle, id);
        static_cast<Point&>(prisoner) = backAlong(path, behind += APART); // on ground that the guard has just walked over
        prisoner.face = guard.face;
        if (!isHeld(battle, prisoner)) continue;
        std::erase(guard.prisoners, id);
        action.events.push_back(event::HandedIn{id, guard.id});
    }
    settle(guard);
}

void fetchPrisoners(Battle& battle, Outcome& outcome) {
    std::vector<const Unit*> fetched;
    for (const Unit& unit : battle.units) {
        if (unit.hasGivenUp && !guardOf(battle, unit) && !isHeld(battle, unit) && isAmongHisOwn(battle, unit)) fetched.push_back(&unit);
    }
    std::list<Unit> gone;
    for (const Unit* unit : fetched) {
        outcome.events.push_back(event::Fetched{unit->id, *unit});
        transfer(battle.units, *unit, gone);
    }
}

std::vector<const Unit*> prisonersOf(const Battle& battle) {
    const bool isOurField = battle.over && battle.over->winner == 0 && battle.over->why != Ending::Away;
    std::vector<const Unit*> prisoners;
    const auto addAll = [&](const std::list<Unit>& units, auto isCertain) {
        for (const Unit& unit : units) {
            if (unit.side == 1 && unit.hasGivenUp && isCertain(unit)) prisoners.push_back(&unit);
            for (const Unit& rider : unit.riders) {
                if (rider.side == 1 && rider.hasGivenUp) prisoners.push_back(&rider);
            }
        }
    };
    addAll(battle.units, [&](const Unit& unit) { return isOurField || guardOf(battle, unit) || isHeld(battle, unit); });
    addAll(battle.away, [](const Unit&) { return true; });
    return prisoners;
}

} // namespace kombat
