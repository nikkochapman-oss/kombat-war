#include "Kombat/ParkedVehicles.h"

#include "Kombat/Crews.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double AT_THE_DOOR = 6;      // metres from its side within which somebody can get in
constexpr double BURNT = 70, TORN = 100; // harm to whoever sits in it: when something comes through or it burns, and when it blows up

/** Somebody inside with this id. */
Unit* findRider(Unit& vehicle, int id) {
    const auto rider = std::ranges::find(vehicle.riders, id, &Unit::id);
    return rider == vehicle.riders.end() ? nullptr : &*rider;
}

std::vector<int> idsOf(const std::list<Unit>& units) {
    std::vector<int> ids;
    for (const Unit& unit : units) ids.push_back(unit.id);
    return ids;
}

/** Whoever has this job in it. */
const Unit* riderDoing(const Unit& vehicle, Station station) {
    const std::span<const std::string_view> jobs = kindOf(vehicle).jobs;
    return riderAt(vehicle, static_cast<std::size_t>(std::ranges::find(jobs, station, stationNamed) - jobs.begin()));
}

bool hasRadioman(const Battle& battle, const Unit& vehicle) {
    return std::ranges::any_of(vehicle.riders, [&](const Unit& rider) { return isFighting(rider) && isOnRadio(battle, rider); });
}

/** A place where he can stand right beside it. */
Point besideIt(const Battle& battle, const Unit& unit, const Unit& vehicle) {
    constexpr int DIRECTIONS = 12;
    for (int i = 0; i < DIRECTIONS; i++) {
        const Point offset = facing(0, kindOf(vehicle).size + AT_THE_DOOR / 2, vehicle.face + math::HALF_TURN + i * 2 * math::HALF_TURN / DIRECTIONS); // behind it first
        const Point at = {vehicle.x + offset.x, vehicle.z + offset.z};
        if (canWalkOn(*battle.map, at) && !crowded(battle, unit, at)) return at;
    }
    return vehicle;
}

/** Out onto the field, at this place. */
void stepOut(Battle& battle, Unit& vehicle, Unit& rider, Point at) {
    rider.x = at.x;
    rider.z = at.z;
    rider.seat.reset();
    transfer(vehicle.riders, rider, battle.units);
}

/** Works out who does which job now. With nobody left in it the vehicle belongs to nobody. */
void manSeats(Battle& battle, Unit& vehicle) {
    std::ranges::fill(vehicle.wounds, Wound::Dead);
    for (const Unit& rider : vehicle.riders) {
        if (rider.seat) vehicle.wounds[*rider.seat] = rider.isHurt ? Wound::Light : Wound::None;
    }
    for (const Station station : {Station::Drive, Station::Gun}) { // it is as good as its gunner, or else as its driver
        const Unit* rider = riderDoing(vehicle, station);
        if (rider) vehicle.skill = rider->skill;
    }
    if (std::ranges::any_of(vehicle.riders, isFighting)) return;
    for (const int id : idsOf(vehicle.riders)) { // prisoners whose guard has gone down
        Unit& rider = *findRider(vehicle, id);
        stepOut(battle, vehicle, rider, besideIt(battle, rider, vehicle));
    }
    vehicle.isParked = true;
    vehicle.isTaken = false;
    vehicle.left = 0;
    vehicle.sector.reset();
}

/** Splinters hit him where he sits. Whoever goes down stays inside as a casualty. */
void hurtRider(Battle& battle, Unit& vehicle, int id, double harm, Action& action) {
    Unit& rider = *findRider(vehicle, id);
    const std::optional<std::size_t> seat = rider.seat;
    stepOut(battle, vehicle, rider, vehicle);
    injureByBlast(battle, rider, harm, action);
    if (isOnField(battle, rider)) {
        rider.seat = seat;
        transfer(battle.units, rider, vehicle.riders);
    } else if (const auto casualty = std::ranges::find(battle.casualties, id, &Casualty::id); casualty != battle.casualties.end()) {
        casualty->carrier = vehicle.id;
    }
    manSeats(battle, vehicle);
}

} // namespace

bool knowsJob(const Unit& vehicle, std::size_t job) {
    const Unit* rider = riderAt(vehicle, job);
    const std::string_view name = kindOf(vehicle).jobs[job];
    return !rider || (name == "Driver" ? rider->drives : name == "Gunner" ? rider->guns : true);
}

Unit& marksmanOf(Unit& unit, const Weapon& weapon) {
    if (!unit.isTaken) return unit;
    const Unit* rider = riderDoing(unit, stationOf(unit, weapon));
    return rider ? *findRider(unit, rider->id) : unit;
}

const Unit& bringerOf(const Unit& unit) {
    const Unit* driver = unit.isTaken ? riderDoing(unit, Station::Drive) : nullptr;
    return driver ? *driver : unit;
}

bool mistakes(const Unit& unit, const Unit& other) { return unit.isAllied && unit.side == other.side && other.isTaken && !other.isIdentified; }

const Unit* riderAt(const Unit& vehicle, std::size_t job) {
    const auto rider = std::ranges::find_if(vehicle.riders, [&](const Unit& other) { return job < vehicle.seats.size() && other.seat == vehicle.seats[job]; });
    return rider == vehicle.riders.end() ? nullptr : &*rider;
}

std::size_t roomIn(const Battle& battle, const Unit& vehicle) {
    const std::size_t lying = static_cast<std::size_t>(std::ranges::count(battle.casualties, vehicle.id, &Casualty::carrier));
    return kindOf(vehicle).jobs.size() + static_cast<std::size_t>(kindOf(vehicle).seats) - vehicle.riders.size() - lying;
}

// ── Getting in and out ──

Refusal whyNoGettingIn(const Battle& battle, const Unit& unit, const Unit& vehicle, std::optional<std::size_t> job) {
    const bool isTheirs = vehicle.isTaken && vehicle.side != unit.side;
    if (!isSoldier(unit) || !isFighting(unit) || isTheirs || !(vehicle.isParked || vehicle.isTaken)) return Refusal::NotNow;
    if (job && *job >= kindOf(vehicle).jobs.size()) return Refusal::NoSuchSeat;
    if (job && riderAt(vehicle, *job)) return Refusal::SeatTaken;
    if (job && (unit.carrying || !unit.prisoners.empty())) return Refusal::HandsFull;
    if (isFlying(battle, unit)) return Refusal::AlreadyFlying;
    if (1 + (unit.carrying ? 1 : 0) + unit.prisoners.size() > roomIn(battle, vehicle)) return Refusal::NotEnoughSeats;
    if (!canPay(unit, costOf(unit, Deed::GetIn))) return Refusal::NotEnoughTime;
    return gap(unit, vehicle) > kindOf(vehicle).size + AT_THE_DOOR ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doGetIn(Battle& battle, Unit& unit, Unit& vehicle, std::optional<std::size_t> job) {
    if (battle.over || !isActive(battle, unit) || whyNoGettingIn(battle, unit, vehicle, job) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::GetIn{unit.id, vehicle.id, job});
    pay(unit, costOf(unit, Deed::GetIn));
    unit.sector.reset();
    unit.isJamming = false;
    if (vehicle.isParked) {
        vehicle.isParked = false;
        vehicle.isTaken = true;
        vehicle.side = unit.side;
    }
    if (vehicle.acted != battle.turn) {
        joinGroup(battle, vehicle, unit, Reason::Manned);
        vehicle.main = vehicle.bonus = false; // nobody has found the switches yet
    }
    if (const auto casualty = std::ranges::find(battle.casualties, unit.id, &Casualty::carrier); casualty != battle.casualties.end()) casualty->carrier = vehicle.id;
    unit.carrying = 0;
    for (const int prisoner : unit.prisoners) transfer(battle.units, *findUnit(battle, prisoner), vehicle.riders);
    if (job) unit.seat = vehicle.seats[*job];
    transfer(battle.units, unit, vehicle.riders);
    manSeats(battle, vehicle);
    Action action;
    carryRiders(battle, vehicle, action);
    waitForCompany(battle, vehicle);
    guide(battle);
    action.events.push_back(event::GotIn{unit.id, vehicle.id, job});
    return Outcome{std::move(action.events)};
}

Refusal whyNoGettingOut(const Battle& battle, const Unit& vehicle, int id, Point at) {
    const auto rider = std::ranges::find(vehicle.riders, id, &Unit::id);
    if (!vehicle.isTaken || rider == vehicle.riders.end() || !isFighting(*rider)) return Refusal::NobodyAboard;
    if (!isPoint(at) || !isInArea(battle, at)) return Refusal::OffTheMap;
    if (gap(vehicle, at) > UNLOAD_RANGE) return Refusal::TooFarFromVehicle;
    return canWalkOn(*battle.map, at) && !crowded(battle, *rider, at) ? Refusal::Allowed : Refusal::NoRoom;
}

std::optional<Outcome> doGetOut(Battle& battle, Unit& vehicle, int id, Point at) {
    if (battle.over || !isActive(battle, vehicle) || whyNoGettingOut(battle, vehicle, id, at) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::GetOut{vehicle.id, id, at});
    const Known known = knownEnemies(battle, vehicle.side);
    Unit& rider = *findRider(vehicle, id);
    const Point door = vehicle;
    const bool hasWorked = rider.seat && (vehicle.moved || vehicle.loud);
    stepOut(battle, vehicle, rider, at);
    rider.face = guardFace(battle, rider, at);
    if (rider.acted == battle.turn || hasWorked) pay(rider, rider.points); // the ride was his turn, or what he did in his seat
    else joinGroup(battle, rider, vehicle, Reason::Dismounted);
    for (const int prisoner : rider.prisoners) transfer(vehicle.riders, *findRider(vehicle, prisoner), battle.units);
    Action action;
    leadAlong(battle, rider, {door, at}, action);
    waitForCompany(battle, rider);
    waitForCompany(battle, vehicle);
    manSeats(battle, vehicle);
    guide(battle);
    action.events.push_back(event::GotOut{id, vehicle.id, at});
    return Outcome{std::move(action.events), findsNewEnemy(battle, rider.side, known)};
}

void carryRiders(Battle& battle, Unit& vehicle, Action& action) {
    if (vehicle.isTaken) {
        for (Unit& rider : vehicle.riders) {
            rider.x = vehicle.x;
            rider.z = vehicle.z;
        }
    }
    for (Casualty& casualty : battle.casualties) {
        if (casualty.carrier != vehicle.id) continue;
        casualty.x = vehicle.x;
        casualty.z = vehicle.z;
        if (!takeIn(battle, casualty, action, vehicle.id)) continue;
        noteRescue(battle, vehicle, casualty);
        casualty.carrier = 0;
    }
}

// ── Telling the allies ──

Refusal whyNoTelling(const Battle& battle, const Unit& unit) {
    const auto isUnknown = [&](const Unit& other) { return other.isTaken && other.side == unit.side && !other.isIdentified; };
    if (!isFighting(unit) || std::ranges::none_of(battle.units, isUnknown)) return Refusal::NotNow;
    if (!(unit.isTaken ? hasRadioman(battle, unit) : isSoldier(unit) && isOnRadio(battle, unit))) return Refusal::NoRadio;
    return unit.isTaken || canPay(unit, costOf(unit, Deed::Tell)) ? Refusal::Allowed : Refusal::NotEnoughTime; // a passenger has time to talk
}

std::optional<Outcome> doTell(Battle& battle, Unit& unit) {
    if (battle.over || !isActive(battle, unit) || whyNoTelling(battle, unit) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::TellAllies{unit.id});
    if (usesPoints(unit)) pay(unit, costOf(unit, Deed::Tell));
    for (Unit& other : battle.units) other.isIdentified |= other.isTaken && other.side == unit.side;
    return Outcome{{event::AlliesTold{unit.id}}};
}

// ── Getting hurt inside ──

void hurtAboard(Battle& battle, Unit& vehicle, Plate plate, Action& action) {
    std::vector<int> inReach;
    for (const Unit& rider : vehicle.riders) {
        if (isFighting(rider) && (rider.seat || plate != Plate::Front)) inReach.push_back(rider.id); // the crew sits in front
    }
    if (inReach.empty()) return;
    hurtRider(battle, vehicle, inReach[static_cast<std::size_t>(random(battle.rng) * static_cast<double>(inReach.size()))], BURNT, action);
}

void tearAboard(Battle& battle, Unit& vehicle, double share, Action& action) {
    for (Casualty& casualty : battle.casualties) {
        if (casualty.carrier != vehicle.id || casualty.severity == Severity::Deadly || random(battle.rng) >= share) continue;
        die(battle, casualty);
        tell(action, event::Aid::Died, casualty);
    }
    for (const int id : idsOf(vehicle.riders)) {
        const Unit* rider = findRider(vehicle, id); // a prisoner may be out by now, after his guard
        if (rider && isFighting(*rider) && random(battle.rng) < share) hurtRider(battle, vehicle, id, TORN, action);
    }
}

void climbOut(Battle& battle, Unit& vehicle, Action& action) {
    for (Casualty& casualty : battle.casualties) {
        if (casualty.carrier != vehicle.id) continue;
        casualty.carrier = 0;
        casualty.x = vehicle.x;
        casualty.z = vehicle.z;
    }
    if (!vehicle.isTaken) return;
    for (const int id : idsOf(vehicle.riders)) {
        Unit& rider = *findRider(vehicle, id);
        stepOut(battle, vehicle, rider, besideIt(battle, rider, vehicle));
        if (isFighting(rider) && random(battle.rng) >= BAIL_OUT_CHANCE) injureByBlast(battle, rider, BURNT, action);
    }
    guide(battle);
}

std::vector<const Unit*> takenVehicles(const Battle& battle) {
    std::vector<const Unit*> vehicles;
    for (const std::list<Unit>* units : {&battle.units, &battle.away}) {
        for (const Unit& unit : *units) {
            if (unit.isTaken && unit.side == 0) vehicles.push_back(&unit);
        }
    }
    return vehicles;
}

} // namespace kombat
