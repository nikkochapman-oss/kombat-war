#include "Kombat/Works.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double SCRAPE_WORK = 16;    // action points for a finished one: two turns of a regular
constexpr double LEAST_DIG = 3;       // points that are worth taking out the spade for
constexpr double DOORWAY = .9;        // how far to either side of its entrance a dugout is open: radians
constexpr double BACKBLAST = 60;      // damage to everybody in a closed place out of which somebody fires a rocket
constexpr double THROUGH_DOOR = .5;   // share of its shelter that is left against a blast in front of the entrance

bool isRoofed(const Work& work) { return work.kind == WorkKind::Dugout; }
bool isInside(const Work& work, Point at) { return gap(work, at) <= detailsOf(work.kind).r; }
bool isAtDoor(const Work& work, Point from) { return isInArc(work.face, DOORWAY, work, from); }

/** A half-finished scrape is worth half as much. */
double finished(const Work& work) { return work.kind == WorkKind::Scrape ? 1 - work.left / SCRAPE_WORK : 1; }

bool isSoft(Ground ground) { return ground == Ground::Field || ground == Ground::Woods || ground == Ground::Mud; }

} // namespace

const WorkDetails& detailsOf(WorkKind kind) {
    static constexpr EnumArray<WorkKind, WorkDetails> DETAILS = {{{
        {.name = "Scrape", .tip = "A shallow hollow behind a little earth. Helps whoever lies in it.", .r = 2, .fire = .45, .fragments = .5},
        {.name = "Trench", .tip = "Stops most of what comes from the side. Nothing overhead.", .r = 3, .fire = .6, .fragments = .51, .above = .25},
        {.name = "Dugout", .tip = "Logs and earth overhead. Mind the entrance.", .r = 4, .fire = .5, .fragments = .95, .above = .95, .roof = 9},
    }}};
    return DETAILS[kind];
}

std::optional<Work> workAt(const Field& field, Point at) {
    std::optional<Work> best;
    for (const Work& work : field.works) {
        if (isInside(work, at) && (!best || work.kind > best->kind)) best = work;
    }
    if ((!best || best->kind < WorkKind::Trench) && field.map.kindAt(at) == Ground::Trench) return Work{at, WorkKind::Trench, 0, 0};
    return best;
}

bool isWalledOff(const Field& field, Point from, Point to) {
    return std::ranges::any_of(field.works, [&](const Work& work) {
        const bool isFrom = isInside(work, from), isTo = isInside(work, to);
        return isRoofed(work) && isFrom != isTo && !isAtDoor(work, isFrom ? to : from);
    });
}

double stopsFire(const Field& field, Point at, Posture posture) {
    const std::optional<Work> work = workAt(field, at);
    if (!work || (work->kind == WorkKind::Scrape && posture != Posture::Prone)) return 0;
    return detailsOf(work->kind).fire * finished(*work);
}

double stopsBlast(const Field& field, Point at, Posture posture, Point blast, bool isAirburst, bool cameIn) {
    const std::optional<Work> work = workAt(field, at);
    if (!work || (work->kind == WorkKind::Scrape && posture != Posture::Prone)) return 0;
    const WorkDetails& details = detailsOf(work->kind);
    if (isInside(*work, blast) && isRoofed(*work)) return cameIn ? 0 : details.above;
    if (isRoofed(*work) && isAtDoor(*work, blast)) return details.fragments * THROUGH_DOOR;
    return (isAirburst ? details.above : details.fragments) * finished(*work);
}

Point wayOut(const Battle& battle, const Unit& unit, double metres) {
    const std::optional<Work> work = workAt(battle, unit);
    return facing(0, metres, work && isRoofed(*work) ? work->face : unit.face);
}

void crushRoofs(Battle& battle, const Rings& rings, Point at, Action& action) {
    std::erase_if(battle.works, [&](const Work& work) {
        const bool isCrushed = isRoofed(work) && isInside(work, at) && rings.lethal > detailsOf(work.kind).roof;
        if (isCrushed) action.events.push_back(event::Collapsed{work});
        return isCrushed;
    });
}

void burnInside(Battle& battle, const Weapon& weapon, Point at, Action& action) {
    const std::optional<Work> work = workAt(battle, at);
    if (!weapon.backblast || !work || !isRoofed(*work)) return;
    std::vector<int> inside;
    for (const Unit& unit : battle.units) {
        if (isSoldier(unit) && isInside(*work, unit)) inside.push_back(unit.id);
    }
    for (const int id : inside) {
        if (Unit* unit = findUnit(battle, id)) injureByBlast(battle, *unit, BACKBLAST, action);
    }
}

// ── Digging ──

Refusal whyNoDigging(const Battle& battle, const Unit& unit) {
    if (!isSoldier(unit)) return Refusal::NotNow;
    if (unit.carrying) return Refusal::HandsFull;
    if (isFlying(battle, unit)) return Refusal::AlreadyFlying;
    const std::optional<Work> work = workAt(battle, unit);
    if (work && work->left == 0) return Refusal::AlreadyDugIn;
    if (!isSoft(battle.map->kindAt(unit))) return Refusal::GroundTooHard;
    return canPay(unit, LEAST_DIG) ? Refusal::Allowed : Refusal::NotEnoughTime;
}

std::optional<Outcome> doDig(Battle& battle, Unit& unit) {
    if (battle.over || !isActive(battle, unit) || whyNoDigging(battle, unit) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Dig{unit.id});
    auto scrape = std::ranges::find_if(battle.works, [&](const Work& work) { return work.kind == WorkKind::Scrape && isInside(work, unit); });
    if (scrape == battle.works.end()) scrape = battle.works.insert(scrape, Work{unit, WorkKind::Scrape, unit.face, SCRAPE_WORK});
    scrape->left = std::max(0.0, scrape->left - unit.points * traitFactor(unit, &Effects::digs));
    unit.posture = Posture::Prone;
    pay(unit, unit.points);
    return Outcome{{event::Dug{unit.id, *scrape, scrape->left == 0}}};
}

} // namespace kombat
