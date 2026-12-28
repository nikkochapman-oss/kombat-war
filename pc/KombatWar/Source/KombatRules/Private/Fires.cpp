#include "Kombat/Fires.h"

#include <iterator>

#include "Kombat/Drones.h"
#include "Kombat/Kit.h"
#include "Kombat/Weather.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double FIRST_ERROR = 40;    // metres that the first rounds are off when a regular watches with his own eyes
constexpr double LEARNT = .55;        // share of that which he takes away with one correction
constexpr double WORST_PICTURE = 2.6, BEST_PICTURE = .6; // factor on the error through the camera of a drone, from the worst to the best
constexpr double SHARES_PICTURE = 15; // metres from the pilot within which somebody else sees his screen
constexpr double SAME_PLACE = 40;     // metres by which a place may differ for the corrections to count
constexpr double RIGHT_BESIDE = 1.5 * CELL; // metres between the gunner and whoever hands him the rounds, as for anything else that changes hands
constexpr int CALL = 4, SHIFT = 2, WITH_HELP = 4, ALONE = 8; // action points
constexpr int NEXT_CALL = 2;          // rounds between the last salvo of a battery and the next call it takes
constexpr double DUCKING = 30;        // metres round a round within which the other side goes down

bool isCarried(BatteryId battery) { return battery == BatteryId::Mortar60; }
const Weapon& shellOf(BatteryId battery, bool isSmoke) { return isSmoke ? detailsOf(battery).smoke : detailsOf(battery).he; }

/** Who gives the order over the radio: a drone has the turn while its pilot flies it. */
const Unit& voiceOf(const Battle& battle, const Unit& unit) {
    const Unit* pilot = pilotOf(battle, unit);
    return pilot ? *pilot : unit;
}

bool hasView(const Battle& battle, const Unit& eyes, Point at) { return gap(eyes, at) <= viewOf(battle, eyes) && clear(battle, eyes, eyeOf(eyes), at, 1); }

/** Factor on somebody's error from how well he sees a place: 1 with his own eyes. Nothing if he does not see it at all. */
std::optional<double> pictureOf(const Battle& battle, const Unit& observer, Point at) {
    std::optional<double> best;
    if (!isFlying(battle, observer) && hasView(battle, observer, at)) best = 1;
    for (const Unit& drone : battle.units) {
        const Unit* pilot = drone.side == observer.side ? pilotOf(battle, drone) : nullptr;
        if (!pilot || gap(*pilot, observer) > SHARES_PICTURE || !hasView(battle, drone, at)) continue;
        const double picture = std::lerp(WORST_PICTURE, BEST_PICTURE, kindOf(drone).camera);
        if (!best || picture < *best) best = picture;
    }
    return best;
}

/** How good somebody is at this from where he is: 1 for a regular with his own eyes, 0 if he sees nothing. */
double skillOf(const Battle& battle, const Unit& observer, Point at) {
    const std::optional<double> picture = pictureOf(battle, observer, at);
    const bool canWatch = picture && isSoldier(observer) && isFighting(observer) && !isPinned(observer) && !isOffTheLeash(observer);
    return canWatch ? rankAt(observer.skill).aim * traitFactor(observer, &Effects::observes) / *picture : 0;
}

/** Somebody beside the gunner who has rounds for him. */
const Unit* helperOf(const Battle& battle, const Unit& gunner, WeaponId shell) {
    const auto helper = std::ranges::find_if(battle.units, [&](const Unit& other) {
        return other.id != gunner.id && other.side == gunner.side && isSoldier(other) && isFighting(other) && !isPinned(other) && other.ammo[shell] > 0 && gap(other, gunner) <= RIGHT_BESIDE;
    });
    return helper == battle.units.end() ? nullptr : &*helper;
}

/** The guns behind one side that answer a call. Works on a battle that may be changed and on one that may not. */
auto* supportFor(auto& battle, int side, BatteryId battery) {
    const auto support = std::ranges::find_if(battle.support, [&](const Support& other) { return other.side == side && other.battery == battery; });
    return support == battle.support.end() ? nullptr : &*support;
}

/** Fire of this battery that somebody has called and that still falls. */
auto* missionOf(auto& battle, const Unit& observer, BatteryId battery) {
    const auto mission = std::ranges::find_if(battle.missions, [&](const FireMission& other) { return other.battery == battery && other.laying.observer == observer.id; });
    return mission == battle.missions.end() ? nullptr : &*mission;
}

Refusal whyNoMortar(const Battle& battle, const Unit& gunner, bool isSmoke) {
    const Weapon& shell = shellOf(BatteryId::Mortar60, isSmoke);
    const std::optional<Work> work = workAt(battle, gunner);
    if (!weaponOf(gunner, detailsOf(BatteryId::Mortar60).he.id)) return Refusal::NotNow;
    if (gunner.ammo[shell.id] == 0 && !helperOf(battle, gunner, shell.id)) return Refusal::NoneLeft;
    return work && work->kind == WorkKind::Dugout ? Refusal::RoofOverhead : Refusal::Allowed;
}

Refusal whyNoSupport(const Battle& battle, const Unit& caller, BatteryId battery) {
    const Support* support = supportFor(battle, caller.side, battery);
    if (!support) return Refusal::NotNow;
    if (!isOnRadio(battle, caller)) return Refusal::NoRadio;
    if (missionOf(battle, caller, battery)) return Refusal::Allowed; // he only shifts it
    if (support->missions == 0) return Refusal::NoneLeft;
    return support->busyUntil > battle.turn ? Refusal::BatteryBusy : Refusal::Allowed;
}

/** So far from where they should fall, in any direction. */
Point astray(Battle& battle, double least, double most) {
    const double angle = random(battle.rng) * 2 * math::HALF_TURN, off = least + (most - least) * random(battle.rng);
    return {math::cos(angle) * off, math::sin(angle) * off};
}

bool isSamePlace(const Laying& before, Point at) { return gap(before.at, at) <= SAME_PLACE; }

/** Has the same observer just seen where the last rounds from this gun fell there? */
bool hasSeenFall(const std::optional<Laying>& before, const Unit& observer, Point at, Point gun) { return before && before->observer == observer.id && isSamePlace(*before, at) && gap(before->gun, gun) < 1; }

/** Points a gun at a place, better than before if somebody corrects it. */
Laying lay(Battle& battle, const std::optional<Laying>& before, const Unit& observer, Point at, Point gun = {}) {
    if (hasSeenFall(before, observer, at, gun)) {
        const double left = 1 - std::min(.9, LEARNT * skillOf(battle, observer, at));
        return {observer.id, at, {before->off.x * left, before->off.z * left}, gun};
    }
    const double error = errorOf(battle, observer, at);
    return {observer.id, at, astray(battle, error * .5, error * 1.5), gun};
}

/** Whoever of this side is near gets down, each in his own way. */
void duck(Battle& battle, int side, Point at, double within, Action& action) {
    std::vector<int> near;
    for (const Unit& unit : battle.units) {
        if (unit.side == side && isSoldier(unit) && isFighting(unit) && gap(unit, at) < within) near.push_back(unit.id);
    }
    for (const int id : near) takeCover(battle, *findUnit(battle, id), at, action);
}

/** One round after another comes down. `crew`: their rank. `by`: id of the unit whose success it is. */
void fall(Battle& battle, BatteryId id, bool isSmoke, const Laying& laying, int crew, int side, int by, Action& action) {
    const Battery& battery = detailsOf(id);
    const Weapon& shell = shellOf(id, isSmoke);
    const Point aim = {laying.at.x + laying.off.x, laying.at.z + laying.off.z};
    action.events.push_back(event::Incoming{id, laying.at});
    if (!isSmoke) duck(battle, side, laying.at, shell.blast->light + FIRST_ERROR, action);
    for (int round = 0; round < battery.rounds; round++) {
        const Point off = astray(battle, 0, battery.spread / rankAt(crew).aim), at = {std::clamp(aim.x + off.x, 1.0, MW - 1), std::clamp(aim.z + off.z, 1.0, MH - 1)};
        if (isSmoke) {
            battle.smokes.push_back({at, shell.cloudR, SMOKE_ROUNDS});
            action.events.push_back(event::Smoke{0, at, at, shell.cloudR, true});
            continue;
        }
        explode(battle, shell, at, action);
        duck(battle, 1 - side, at, DUCKING, action);
    }
    Unit* credited = findUnit(battle, by);
    if (credited) rememberScares(battle, *credited, action, 0);
    for (const Unit& lost : action.gone) {
        if (credited && lost.side != side) noteKill(battle, *credited, lost);
    }
}

Outcome fireMortar(Battle& battle, Unit& gunner, bool isSmoke, Point at) {
    const Weapon& shell = shellOf(BatteryId::Mortar60, isSmoke);
    const Unit& observer = *observerFor(battle, gunner, BatteryId::Mortar60, at);
    pay(gunner, fireCallCost(battle, gunner, BatteryId::Mortar60, isSmoke));
    const Unit* helper = helperOf(battle, gunner, shell.id);
    (helper ? *findUnit(battle, helper->id) : gunner).ammo[shell.id]--;
    gunner.loud = true;
    note(battle, gunner, &ServiceRecord::shots);
    gunner.laying = lay(battle, gunner.laying, observer, at, gunner);
    const int crew = has(gunner, SoldierTrait::MortarMan) ? gunner.skill : std::max(CONSCRIPT, gunner.skill - 1);
    Action action;
    action.events.push_back(event::FireCalled{gunner.id, observer.id, BatteryId::Mortar60, at, 0});
    fall(battle, BatteryId::Mortar60, isSmoke, Laying(*gunner.laying), crew, gunner.side, gunner.id, action);
    checkVictory(battle);
    return {std::move(action.events)};
}

Outcome callSupport(Battle& battle, Unit& unit, BatteryId battery, bool isSmoke, Point at) {
    const Unit& caller = voiceOf(battle, unit);
    if (usesPoints(unit)) pay(unit, fireCallCost(battle, unit, battery, isSmoke));
    else unit.main = false;
    if (FireMission* running = missionOf(battle, caller, battery)) {
        if (isSamePlace(running->laying, at)) running->laying.at = at; // he has seen nothing new, and corrects when the next rounds have fallen
        else running->laying = lay(battle, std::nullopt, caller, at);
        running->isSmoke = isSmoke;
        return {{event::FireCalled{unit.id, caller.id, battery, at, running->due - battle.turn}}};
    }
    Support& support = *supportFor(battle, caller.side, battery);
    const int delay = std::max(1, detailsOf(battery).delay - (has(caller, SoldierTrait::ClearVoice) ? 1 : 0));
    const int due = battle.turn + delay, salvos = detailsOf(battery).salvos;
    support.missions--;
    support.busyUntil = due + salvos - 1 + NEXT_CALL; // for everybody else at once
    note(battle, caller, &ServiceRecord::firesCalled);
    battle.missions.push_back({battery, isSmoke, caller.side, support.skill, due, salvos, lay(battle, std::nullopt, caller, at)});
    return {{event::FireCalled{unit.id, caller.id, battery, at, delay}}};
}

} // namespace

const Unit* observerFor(const Battle& battle, const Unit& unit, BatteryId battery, Point at) {
    if (!isCarried(battery)) {
        const Unit& caller = voiceOf(battle, unit);
        return skillOf(battle, caller, at) > 0 ? &caller : nullptr;
    }
    const Unit* best = nullptr;
    for (const Unit& other : battle.units) {
        const bool canTell = other.side == unit.side && (other.id == unit.id || gap(other, unit) <= SHARES_PICTURE || (isOnRadio(battle, other) && isOnRadio(battle, unit)));
        if (canTell && skillOf(battle, other, at) > (best ? skillOf(battle, *best, at) : 0)) best = &other;
    }
    return best;
}

double errorOf(const Battle& battle, const Unit& observer, Point at) { return FIRST_ERROR / skillOf(battle, observer, at); }

bool isCorrection(const Battle& battle, const Unit& unit, BatteryId battery, Point at) {
    const Unit* observer = observerFor(battle, unit, battery, at);
    if (isCarried(battery)) return observer && hasSeenFall(unit.laying, *observer, at, unit);
    const FireMission* running = missionOf(battle, voiceOf(battle, unit), battery);
    return observer && running && running->salvos < detailsOf(battery).salvos && isSamePlace(running->laying, at);
}

int fireCallCost(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke) {
    if (isCarried(battery)) return helperOf(battle, unit, shellOf(battery, isSmoke).id) ? WITH_HELP : ALONE;
    return missionOf(battle, voiceOf(battle, unit), battery) ? SHIFT : CALL;
}

Refusal whyNoFireCall(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke) {
    const bool isDrone = kindOf(unit).air && pilotOf(battle, unit);
    if (!isSoldier(unit) && !(isDrone && !isCarried(battery))) return Refusal::NotNow;
    if (voiceOf(battle, unit).carrying) return Refusal::HandsFull;
    if (const Refusal refusal = isCarried(battery) ? whyNoMortar(battle, unit, isSmoke) : whyNoSupport(battle, voiceOf(battle, unit), battery); refusal != Refusal::Allowed) return refusal;
    if (isDrone) return unit.main ? Refusal::Allowed : Refusal::ActionUsed;
    return canPay(unit, fireCallCost(battle, unit, battery, isSmoke)) ? Refusal::Allowed : Refusal::NotEnoughTime;
}

Refusal whyNoFireCall(const Battle& battle, const Unit& unit, BatteryId battery, bool isSmoke, Point at) {
    if (const Refusal refusal = whyNoFireCall(battle, unit, battery, isSmoke); refusal != Refusal::Allowed) return refusal;
    if (!isPoint(at)) return Refusal::OffTheMap;
    const Battery& mortar = detailsOf(battery);
    if (isCarried(battery) && gap(unit, at) < mortar.min) return Refusal::TooClose;
    if (isCarried(battery) && gap(unit, at) > mortar.range) return Refusal::OutOfRange;
    return observerFor(battle, unit, battery, at) ? Refusal::Allowed : Refusal::NotInSight;
}

std::vector<int> dangerClose(const Battle& battle, const Unit& unit, BatteryId battery, Point at) {
    const Unit* observer = observerFor(battle, unit, battery, at);
    const double within = detailsOf(battery).he.blast->light + detailsOf(battery).spread + (observer ? errorOf(battle, *observer, at) : FIRST_ERROR);
    std::vector<int> inside;
    for (const Unit& other : battle.units) {
        if (other.side == unit.side && !kindOf(other).air && gap(other, at) < within) inside.push_back(other.id);
    }
    return inside;
}

std::optional<Outcome> doCallFire(Battle& battle, Unit& unit, const order::CallFire& call) {
    if (battle.over || !isActive(battle, unit) || whyNoFireCall(battle, unit, call.battery, call.isSmoke, call.at) != Refusal::Allowed) return std::nullopt;
    if (!call.isSmoke && !call.isConfirmed) {
        if (std::vector<int> inside = dangerClose(battle, unit, call.battery, call.at); !inside.empty()) return Outcome{{event::DangerClose{unit.id, call.battery, call.at, std::move(inside)}}};
    }
    battle.orders.push_back(call);
    return isCarried(call.battery) ? fireMortar(battle, unit, call.isSmoke, call.at) : callSupport(battle, unit, call.battery, call.isSmoke, call.at);
}

Refusal whyNoCeaseFire(const Battle& battle, const Unit& unit) {
    const Unit& caller = voiceOf(battle, unit);
    if (std::ranges::none_of(battle.missions, [&](const FireMission& mission) { return mission.laying.observer == caller.id; })) return Refusal::NotNow;
    return isOnRadio(battle, caller) ? Refusal::Allowed : Refusal::NoRadio;
}

std::optional<Outcome> doCeaseFire(Battle& battle, Unit& unit) {
    if (battle.over || !isActive(battle, unit) || whyNoCeaseFire(battle, unit) != Refusal::Allowed) return std::nullopt;
    const int caller = voiceOf(battle, unit).id;
    std::erase_if(battle.missions, [&](const FireMission& mission) { return mission.laying.observer == caller; });
    battle.orders.push_back(order::CeaseFire{unit.id});
    return Outcome{};
}

void fallShells(Battle& battle, Outcome& outcome) {
    for (FireMission& mission : battle.missions) {
        if (mission.due > battle.turn) continue;
        const bool isFirst = mission.salvos == detailsOf(mission.battery).salvos;
        const Unit* observer = findUnit(std::as_const(battle), mission.laying.observer);
        const bool isCorrected = !isFirst && observer && skillOf(battle, *observer, mission.laying.at) > 0 && isOnRadio(battle, *observer);
        if (isCorrected) mission.laying = lay(battle, mission.laying, *observer, mission.laying.at);
        Action action;
        fall(battle, mission.battery, mission.isSmoke, mission.laying, mission.crew, mission.side, mission.laying.observer, action);
        std::ranges::move(action.events, std::back_inserter(outcome.events));
        mission.salvos--;
        mission.due = battle.turn + 1;
    }
    std::erase_if(battle.missions, [](const FireMission& mission) { return mission.salvos == 0; });
}

} // namespace kombat
