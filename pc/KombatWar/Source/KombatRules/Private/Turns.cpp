#include "Kombat/Leaving.h"
#include "Rules.h"

namespace kombat {
namespace {

constexpr double FROZEN = .7;        // share of his turn that is left to somebody who froze
constexpr double UNDER_FIRE = 20;    // pressure from more than a stray round

std::size_t indexOf(int side) { return static_cast<std::size_t>(side); }

// ── Setting up ──

/** Places are worked out for side 0, at the bottom of the map. */
Point placeFor(int side, Point at) { return side ? flip(at) : at; }

/** Whoever of its band came first and is still there. */
const Unit& firstOf(const Battle& battle, const Unit& unit) {
    return *std::ranges::find_if(battle.units, [&](const Unit& other) { return other.side == unit.side && other.band == unit.band; });
}

/** Its side counts for nothing while nobody is in it, except that the player can fire at it. */
void addParked(Battle& battle, const PlannedUnit& planned) {
    Unit& vehicle = addPlanned(battle, 0, planned);
    takeSeats(vehicle, 0);
    vehicle.isParked = true;
    vehicle.side = 1;
}

void addForces(Battle& battle, int side) {
    const Faction faction = battle.sides[indexOf(side)];
    std::vector<KindId> kinds(forcesOf(faction).begin(), forcesOf(faction).end());
    if (battle.size == BattleSize::Full) kinds.insert(kinds.end(), reinforcementsOf(faction).begin(), reinforcementsOf(faction).end());
    for (const Start& start : lineUp(*battle.map, kinds)) addUnit(battle, side, start.kind, placeFor(side, start));
}

Battle emptyBattle(MapPtr map, Faction faction, std::uint32_t seed) {
    Battle battle;
    battle.map = std::move(map);
    battle.seed = battle.rng = seed;
    battle.sides = {faction, faction == Faction::UA ? Faction::RU : Faction::UA};
    return battle;
}

/** What is left to do once all units are on the field. */
void startBattle(Battle& battle) {
    nameCrews(battle);
    enlist(battle);
    if (battle.plan && battle.plan->rearPoint) battle.collectionPoints.push_back({*battle.plan->rearPoint, true});
    for (Unit& unit : battle.units) refresh(unit); // now that it is known who moves faster
    if (!battle.plan || !battle.plan->area) sendFlankers(battle, 1);
    rollOrder(battle);
    startGroup(battle);
}

// ── Turn order ──

/** Neighbours in the order from the same side act together. Entries of the dead stay, so a group never grows mid-turn. */
std::size_t groupEnd(const Battle& battle) {
    std::size_t end = battle.at;
    while (end < battle.order.size() && battle.order[end].side == battle.order[battle.at].side) end++;
    return end;
}

/** Can it do anything at all in its turn? */
bool isFit(const Battle& battle, const Unit& unit) { return isFighting(unit) && !isFlying(battle, unit); }

/** Does it do what it is told in its turn? Works on a battle that may be changed and on one that may not. */
template <class AnyBattle> auto groupOf(AnyBattle& battle, bool withWild) {
    std::vector<decltype(findUnit(battle, 0))> group;
    for (std::size_t i = battle.at; i < groupEnd(battle); i++) {
        const auto unit = findUnit(battle, battle.order[i].id);
        if (unit && isFit(battle, *unit) && (withWild || !isOffTheLeash(*unit))) group.push_back(unit);
    }
    return group;
}

/** Has this wave come onto the field? */
bool hasArrived(const Battle& battle, const Wave& wave) {
    const bool isStillToCome = battle.plan->sideBySide && battle.side == 0; // this round's comes after the player's turn
    return wave.round < battle.turn || (wave.round == battle.turn && !isStillToCome);
}

/** Is nobody of side 0 much nearer to the goal than at the start? Shots from there are no attack. */
bool isLeftAlone(const Battle& battle) {
    constexpr double GAINED = 30; // metres
    double before = MW + MH;
    for (const PlannedUnit& unit : battle.plan->forces[0]) before = std::min(before, gap(unit, battle.goal));
    return std::ranges::none_of(battle.units, [&](const Unit& unit) { return unit.side == 0 && isFighting(unit) && !kindOf(unit).air && gap(unit, battle.goal) < before - GAINED; });
}

/** Brings on the enemies whose time has come. Whoever finds his place taken stands beside it. */
void reinforce(Battle& battle, Outcome& outcome) {
    if (!battle.plan) return;
    if (!isLeftAlone(battle)) std::erase_if(battle.plan->waves, [&](const Wave& wave) { return wave.isAnswerToQuiet && wave.round == battle.turn; }); // they are needed elsewhere
    event::Arrived arrived;
    for (const Wave& wave : battle.plan->waves) {
        if (wave.round != battle.turn) continue;
        for (const PlannedUnit& planned : wave.units) {
            Unit& unit = addPlanned(battle, 1, planned);
            if (crowded(battle, unit, unit)) {
                if (const std::optional<Point> beside = nearestPlace(battle, unit, unit)) put(battle, unit, *beside);
            }
            arrived.units.push_back(unit.id);
            if (battle.plan->sideBySide) battle.order.push_back({unit.id, 1, 0, {}}); // they act at once
        }
    }
    if (arrived.units.empty()) return;
    nameCrews(battle);
    outcome.events.push_back(std::move(arrived));
}

void endRound(Battle& battle, Outcome& outcome) {
    battle.turn++;
    outcome.events.push_back(event::Round{});
    if (!battle.plan || !battle.plan->sideBySide) reinforce(battle, outcome);
    fallShells(battle, outcome);
    loseDrones(battle, outcome);
    holdPoints(battle, outcome);
    fetchPrisoners(battle, outcome);
    destroyByHand(battle, outcome);
    runErrand(battle);
    letOut(battle);
    bleed(battle, outcome);
    strikeAsWritten(battle, outcome);
    letBeatenGo(battle);
    for (Smoke& cloud : battle.smokes) cloud.rounds--;
    std::erase_if(battle.smokes, [](const Smoke& cloud) { return cloud.rounds <= 0; });
    const auto isHolding = [&](int side) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isFighting(unit) && !kindOf(unit).air && gap(unit, battle.goal) < battle.goal.r; });
    };
    const bool ours = isHolding(0), theirs = isHolding(1);
    if (ours && !theirs && canHoldGoal(battle)) battle.hold[0]++;
    if (theirs && !ours) battle.hold[1]++;
    checkVictory(battle);
}

/** Rounds of holding the goal first, then whoever has more left. */
double standing(const Battle& battle, int side) {
    double left = 0;
    for (const Unit& unit : battle.units) {
        if (unit.side == side && isFighting(unit)) left += unit.isTaken ? static_cast<double>(std::ranges::count_if(unit.riders, isFighting)) : health(unit); // the vehicle itself is a windfall
    }
    return battle.hold[indexOf(side)] * 100 + left;
}

// ── Orders as data ──

/** Finds what an order names and carries it out. */
class Dispatcher {
public:
    explicit Dispatcher(Battle& onBattle) : battle(onBattle) {}

    std::optional<Outcome> operator()(const order::Setup&) const { return doSetup(battle); }
    std::optional<Outcome> operator()(const order::Begin&) const { return doBegin(battle); }
    std::optional<Outcome> operator()(const order::End&) const { return battle.setup ? std::nullopt : std::optional(endSide(battle)); }
    std::optional<Outcome> operator()(const order::Retreat&) const { return doRetreat(battle); }
    std::optional<Outcome> operator()(const order::Place& place) const {
        Unit* unit = find(place.unit);
        return unit ? doPlace(battle, *unit, place.at) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Move& move) const {
        Unit* unit = find(move.unit);
        return unit ? doMove(battle, *unit, move.to, move.shape) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Form& form) const {
        Unit* unit = find(form.unit);
        return unit ? doForm(battle, *unit, form.shape, form.face) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Board& board) const {
        Unit *unit = find(board.unit), *carrier = find(board.carrier);
        return unit && carrier ? doBoard(battle, *unit, *carrier) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Unload& unload) const {
        Unit* carrier = find(unload.carrier);
        return carrier ? doUnload(battle, *carrier, unload.at) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Launch& launch) const {
        Unit* team = find(launch.team);
        return team ? doLaunch(battle, *team) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Recall& recall) const {
        Unit* drone = find(recall.drone);
        return drone ? doRecall(battle, *drone) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Fire& fire) const {
        Unit* unit = find(fire.unit);
        const Weapon* carried = unit ? weaponOf(*unit, fire.weapon) : nullptr;
        if (!carried || !hasMode(*carried, fire.mode)) return std::nullopt;
        const Weapon weapon = inMode(*carried, fire.mode);
        if (const Point* point = std::get_if<Point>(&fire.target)) return doFire(battle, *unit, weapon, *point);
        const Unit* target = find(std::get<int>(fire.target));
        return target ? doFire(battle, *unit, weapon, *target) : std::nullopt;
    }

    std::optional<Outcome> operator()(const order::Sector& sector) const {
        Unit* unit = find(sector.unit);
        const Weapon* weapon = unit ? weaponOf(*unit, sector.weapon) : nullptr;
        return weapon ? doSector(battle, *unit, *weapon, sector.at, sector.isFinal) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::HoldFire& hold) const {
        Unit* unit = find(hold.unit);
        return unit ? doHoldFire(battle, *unit, hold.on) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Swap& swap) const {
        Unit* unit = find(swap.unit);
        return unit ? doSwap(battle, *unit, swap.from, swap.to) : std::nullopt;
    }

    std::optional<Outcome> operator()(const order::Pose& pose) const {
        Unit* unit = find(pose.unit);
        return unit ? doPose(battle, *unit, pose.posture) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Suppress& suppress) const {
        Unit* unit = find(suppress.unit);
        const Weapon* weapon = unit ? weaponOf(*unit, suppress.weapon) : nullptr;
        return weapon ? doSuppress(battle, *unit, *weapon, suppress.at) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Treat& treat) const {
        Unit* unit = find(treat.unit);
        return unit ? doTreat(battle, *unit, treat.casualty) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Lift& lift) const {
        Unit* unit = find(lift.unit);
        return unit ? doLift(battle, *unit, lift.casualty) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::SetDown& down) const {
        Unit* unit = find(down.unit);
        return unit ? doSetDown(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Capture& capture) const {
        Unit *unit = find(capture.unit), *prisoner = find(capture.prisoner);
        return unit && prisoner ? doCapture(battle, *unit, *prisoner) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::PassOn& given) const {
        Unit *unit = find(given.unit), *prisoner = find(given.prisoner), *to = find(given.to);
        return unit && prisoner && to ? doPassOn(battle, *unit, *prisoner, *to) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::LeaveBe& left) const {
        Unit* unit = find(left.unit);
        return unit ? doLeaveBe(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::GetIn& in) const {
        Unit *unit = find(in.unit), *vehicle = find(in.vehicle);
        return unit && vehicle ? doGetIn(battle, *unit, *vehicle, in.job) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::GetOut& out) const {
        Unit* vehicle = find(out.vehicle);
        return vehicle ? doGetOut(battle, *vehicle, out.rider, out.at) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::TellAllies& told) const {
        Unit* unit = find(told.unit);
        return unit ? doTell(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Establish& establish) const {
        Unit* unit = find(establish.unit);
        return unit ? doEstablish(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Dig& dig) const {
        Unit* unit = find(dig.unit);
        return unit ? doDig(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Reload& reload) const {
        Unit* unit = find(reload.unit);
        const Weapon* weapon = unit ? weaponOf(*unit, reload.weapon) : nullptr;
        return weapon ? doReload(battle, *unit, *weapon) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::HandOver& given) const {
        Unit *unit = find(given.unit), *to = find(given.to);
        return unit && to ? doHandover(battle, *unit, *to, given.weapon) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Jam& jam) const {
        Unit* unit = find(jam.unit);
        return unit ? doJam(battle, *unit, jam.on) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::CallFire& call) const {
        Unit* unit = find(call.unit);
        return unit ? doCallFire(battle, *unit, call) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::CeaseFire& cease) const {
        Unit* unit = find(cease.unit);
        return unit ? doCeaseFire(battle, *unit) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::CallBack& back) const {
        Unit *leader = find(back.unit), *soldier = find(back.soldier);
        return leader && soldier ? doCallBack(battle, *leader, *soldier) : std::nullopt;
    }
    std::optional<Outcome> operator()(const order::Call& call) const { return doCall(battle, call.call); }

private:
    Unit* find(int id) const { return findUnit(battle, id); }

    Battle& battle;
};

} // namespace

// ── Dice ──

double random(std::uint32_t& rng) {
    rng += 0x6D2B79F5;
    std::uint32_t t = rng;
    t = (t ^ t >> 15) * (t | 1);
    t ^= t + (t ^ t >> 7) * (t | 61);
    return (t ^ t >> 14) / 4294967296.0;
}

double spread(Battle& battle) { return .85 + random(battle.rng) * .3; }

// ── Setting up ──

Battle newBattle(MapPtr map, Faction faction, std::uint32_t seed, BattleSize size, RuleSet rules) {
    Battle battle = emptyBattle(std::move(map), faction, seed);
    battle.rules = rules;
    battle.size = size;
    battle.goal = {battle.map->goal, {GOAL_WIN, GOAL_WIN}, ROUND_LIMIT, std::nullopt};
    for (const int side : {0, 1}) addForces(battle, side);
    startBattle(battle);
    return battle;
}

Battle newBattle(MapPtr map, Faction faction, std::uint32_t seed, Plan plan) {
    Battle battle = emptyBattle(std::move(map), faction, seed);
    battle.goal = plan.goal;
    for (const int side : {0, 1}) {
        for (const PlannedUnit& planned : plan.forces[indexOf(side)]) addPlanned(battle, side, planned);
    }
    for (const PlannedUnit& planned : plan.parked) addParked(battle, planned);
    battle.works = plan.works;
    battle.support = plan.support;
    battle.conditions = plan.conditions;
    for (Casualty& sought : plan.sought) {
        sought.id = battle.nid++;
        battle.casualties.push_back(sought);
    }
    battle.plan = std::move(plan);
    startBattle(battle);
    return battle;
}

Unit& addPlanned(Battle& battle, int side, const PlannedUnit& planned) {
    Unit& unit = addUnit(battle, side, planned.kind, placeFor(side, planned));
    unit.skill = planned.skill;
    unit.fitted = planned.fitted;
    unit.boost = planned.boost;
    unit.isAllied = planned.isAllied;
    unit.traits = planned.traits;
    unit.leads |= planned.leads;
    unit.friends = planned.friends;
    unit.grudges = planned.grudges;
    unit.drives = planned.drives;
    unit.guns = planned.guns;
    if (planned.kit) equip(unit, *planned.kit);
    unit.holdsFire = planned.holdsFire;
    unit.band = planned.band;
    unit.follows = firstOf(battle, unit).id;
    unit.isTarget = planned.isTarget;
    unit.isUnarmed = planned.isUnarmed;
    if (planned.isGuard) {
        unit.guards = Point(unit);
        if (isSoldier(unit)) unit.posture = Posture::Prone; // dug in, and hard to find until he fires
    }
    for (const Weapon& weapon : kindOf(unit).weapons) {
        if (weapon.ammo) unit.ammo[weapon.id] += planned.boost.shells;
    }
    if (!planned.veteran) return unit;
    const PlannedUnit::Veteran& veteran = *planned.veteran;
    unit.uid = veteran.id;
    unit.crew = veteran.crew;
    unit.trait = veteran.trait;
    if (!planned.kit) unit.drones = veteran.drones;
    if (unit.men.empty()) {
        unit.hp = veteran.hp;
        takeSeats(unit, veteran.crew.size());
    }
    for (std::size_t man = veteran.crew.size(); man < unit.men.size(); man++) unit.men[man].hp = 0;
    return unit;
}

Unit& addUnit(Battle& battle, int side, KindId id, Point at) {
    const UnitKind& kind = kindOf(id, battle.rules);
    Unit& unit = battle.units.emplace_back();
    unit.rules = battle.rules;
    unit.x = at.x;
    unit.z = at.z;
    unit.id = battle.nid++;
    unit.side = side;
    unit.kind = id;
    unit.face = side ? math::HALF_TURN : 0;
    unit.hp = kind.hp;
    unit.left = kind.move;
    if (kind.drones) unit.flies = kind.drones->kind, unit.drones = kind.drones->count;
    unit.leads = isSoldier(unit) && kind.jobs[0] == "Squad leader";
    for (const Weapon& weapon : kind.weapons) unit.ammo[weapon.id] = weapon.ammo;
    if (kind.inf) {
        unit.men.resize(static_cast<std::size_t>(kind.men));
        placeSquad(*battle.map, unit, at, unit.face, Shape::Cover);
    } else if (battle.rules == RuleSet::Pc) {
        takeSeats(unit, kind.jobs.size());
    }
    if (usesPoints(unit)) {
        equip(unit, kitOf(id));
        unit.points = unit.allotted = poolOf(unit);
        settle(unit);
    }
    return unit;
}

void refresh(Unit& unit) {
    const double ready = isFrozen(unit) ? FROZEN : 1;
    unit.hasWaited = unit.acted > 0 && !unit.moved && !unit.loud;
    calmDown(unit);
    unit.left = moveOf(unit);
    if (usesPoints(unit)) unit.points = poolOf(unit) * ready, settle(unit);
    reloadIfEmpty(unit);
    unit.allotted = unit.points;
    unit.main = !unit.reloading || isManned(unit, Station::Load); // without a loader the gun is ready every other turn
    unit.bonus = unit.snap = true;
    unit.moved = unit.loud = unit.reloading = false;
    unit.sector.reset();
}

// ── Finding units ──

const Unit* findUnit(const Battle& battle, int id) {
    const auto unit = std::ranges::find(battle.units, id, &Unit::id);
    return unit == battle.units.end() ? nullptr : &*unit;
}

bool isOnField(const Battle& battle, const Unit& unit) {
    return std::ranges::any_of(battle.units, [&](const Unit& other) { return &other == &unit; });
}

void transfer(std::list<Unit>& from, const Unit& unit, std::list<Unit>& to) {
    to.splice(to.end(), from, std::ranges::find_if(from, [&](const Unit& other) { return &other == &unit; }));
}

std::size_t stillToCome(const Battle& battle) {
    if (!battle.plan) return 0;
    std::size_t count = 0;
    for (const Wave& wave : battle.plan->waves) count += hasArrived(battle, wave) || wave.isAnswerToQuiet ? 0 : wave.units.size();
    return count;
}

bool canHoldGoal(const Battle& battle) {
    const auto fighting = std::ranges::count_if(battle.units, [](const Unit& unit) { return unit.side == 0 && isFighting(unit) && !kindOf(unit).air; });
    return !battle.plan || fighting >= battle.plan->fewestToHold;
}

Side1Tally tallyOfSide1(const Battle& battle) {
    Side1Tally tally;
    if (!battle.plan) return tally;
    tally.sent = battle.plan->forces[1].size();
    for (const Wave& wave : battle.plan->waves) tally.sent += hasArrived(battle, wave) || !wave.isAnswerToQuiet ? wave.units.size() : 0;
    tally.left = stillToCome(battle) + static_cast<std::size_t>(std::ranges::count_if(battle.units, [&](const Unit& unit) { return unit.side == 1 && unit.id != battle.shooter && isFighting(unit) && !kindOf(unit).air; }));
    return tally;
}

// ── Turn order: whoever sees first acts first ──

Entry readiness(Battle& battle, const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    Entry entry{unit.id, unit.side, 0, {}};
    const auto add = [&](Reason::Cause cause, int points) {
        entry.score += points;
        entry.why.push_back({cause, points});
    };
    const auto anyFoe = [&](auto condition) {
        return std::ranges::any_of(battle.units, [&](const Unit& other) { return other.side != unit.side && condition(other); });
    };
    const auto isKnown = [&](const Unit& foe) { return seen(battle, unit.side, foe); };
    const auto isWatching = [&](const Unit& foe) { return spotsFrom(battle, foe, foe, unit); };

    add(Reason::Sensors, kind.sense);
    if (unit.skill) add(Reason::Experience, unit.skill);
    if (unit.trait == Trait::Eyes) add(Reason::SharpEyes, EYES_BONUS);
    add(Reason::Roll, 1 + static_cast<int>(random(battle.rng) * 4));
    if (anyFoe([&](const Unit& foe) { return spotsFrom(battle, unit, unit, foe); })) add(Reason::EyesOn, 4);
    else if (anyFoe(isKnown)) add(Reason::SharedSpot, 2);
    if (unit.trait != Trait::Calm && anyFoe(isWatching) && !anyFoe([&](const Unit& foe) { return isWatching(foe) && isKnown(foe); })) add(Reason::Surprised, -4);
    if (std::ranges::any_of(battle.smokes, [&](const Smoke& cloud) { return gap(cloud, unit) < cloud.r + 8; })) add(Reason::InSmoke, -2);
    if (!kind.air && battle.map->ground(unit) > HIGH_GROUND) add(Reason::HighGround, 1);
    return entry;
}

/** Rolls a new round's order, high to low. A second roll settles equal scores. A team that flies a drone leaves its turn to the drone. */
void rollOrder(Battle& battle) {
    struct Roll {
        Entry entry;
        double tie = 0;
    };
    std::vector<Roll> rolls;
    for (const Unit& unit : battle.units) {
        if (isFlying(battle, unit) || !isFighting(unit)) continue;
        Entry entry = readiness(battle, unit);
        rolls.push_back({std::move(entry), random(battle.rng)});
    }
    std::ranges::stable_sort(rolls, [](const Roll& a, const Roll& b) { return a.entry.score != b.entry.score ? a.entry.score > b.entry.score : a.tie > b.tie; });
    if (battle.plan && battle.plan->sideBySide) std::ranges::stable_partition(rolls, [](const Roll& roll) { return roll.entry.side == 0; });
    battle.order.clear();
    for (Roll& roll : rolls) battle.order.push_back(std::move(roll.entry));
    battle.at = 0;
    if (!battle.order.empty()) battle.side = battle.order[0].side;
}

std::vector<const Unit*> active(const Battle& battle) { return groupOf(battle, false); }
std::vector<Unit*> active(Battle& battle) { return groupOf(battle, false); }

bool isActive(const Battle& battle, const Unit& unit) {
    const auto group = std::span(battle.order).subspan(battle.at, groupEnd(battle) - battle.at);
    return std::ranges::find(group, unit.id, &Entry::id) != group.end() && isOnField(battle, unit) && isFit(battle, unit) && (!isOffTheLeash(unit) || battle.running == unit.id);
}

void joinGroup(Battle& battle, Unit& unit, const Unit& companion, Reason::Cause why) {
    std::vector<Entry>& order = battle.order;
    const int score = std::ranges::find(order, companion.id, &Entry::id)->score;
    const auto toCome = order.begin() + static_cast<std::ptrdiff_t>(battle.at);
    order.erase(std::remove_if(toCome, order.end(), [&](const Entry& entry) { return entry.id == unit.id; }), order.end());
    order.insert(order.begin() + static_cast<std::ptrdiff_t>(groupEnd(battle)), {unit.id, unit.side, score, {{why, 0}}});
    refresh(unit);
    spendMetres(unit, unit.left / 2);
    unit.acted = battle.turn;
}

std::size_t startGroup(Battle& battle) {
    if (battle.at < battle.order.size()) battle.side = battle.order[battle.at].side;
    guide(battle);
    const std::vector<Unit*> group = groupOf(battle, true);
    for (Unit* unit : group) {
        if (unit->pressure > UNDER_FIRE) note(battle, *unit, &ServiceRecord::roundsUnderFire);
        if (isPinned(*unit)) note(battle, *unit, &ServiceRecord::roundsPinned);
        refresh(*unit);
        waitForCompany(battle, *unit);
        unit->acted = battle.turn;
    }
    return group.size();
}

/** Ends the acting group's turn and starts the next group with anyone left in it. */
Outcome endSide(Battle& battle) {
    battle.orders.push_back(order::End{});
    Outcome outcome;
    runWild(battle, outcome);
    if (!battle.over && battle.side == 0) loseHope(battle, outcome);
    if (battle.over) return outcome;
    noticeIntruders(battle);
    do {
        const bool isEnemyNext = battle.side == 0;
        battle.at = groupEnd(battle);
        if (isEnemyNext && battle.plan && battle.plan->sideBySide) reinforce(battle, outcome);
        if (battle.at < battle.order.size()) continue;
        endRound(battle, outcome);
        if (battle.over) break;
        rollOrder(battle);
    } while (!startGroup(battle));
    return outcome;
}

std::string describe(const Reason& reason) {
    const std::string_view cause = [&]() -> std::string_view {
        switch (reason.cause) {
            case Reason::Sensors: return "Sensors";
            case Reason::Experience: return "Experience";
            case Reason::SharpEyes: return TRAITS[Trait::Eyes].name;
            case Reason::Roll: return "Roll";
            case Reason::EyesOn: return "Eyes on";
            case Reason::SharedSpot: return "Shared spot";
            case Reason::Surprised: return "Surprised";
            case Reason::InSmoke: return "In smoke";
            case Reason::HighGround: return "High ground";
            case Reason::Launched: return "Launched";
            case Reason::Dismounted: return "Dismounted";
            case Reason::Manned: return "Manned";
        }
        return "";
    }();
    if (reason.points == 0) return std::string(cause);
    return std::string(cause) + (reason.points < 0 ? " −" : " +") + std::to_string(std::abs(reason.points));
}

// ── Victory ──

namespace {

/** Is this a pilot who has an attack drone left, in his bag or in the air? */
bool canStrikeFromAbove(const Battle& battle, const Unit& unit) {
    const bool isAttacker = unit.flies && !kindOf(*unit.flies, battle.rules).weapons.empty();
    return isAttacker && isFighting(unit) && (unit.drones > 0 || isFlying(battle, unit));
}

} // namespace

bool hasBroken(const Battle& battle) {
    if (!battle.plan) return false;
    if (battle.plan->restsOnDrones && stillToCome(battle) == 0 && std::ranges::none_of(battle.units, [&](const Unit& unit) { return unit.side == 1 && canStrikeFromAbove(battle, unit); })) return true;
    if (battle.plan->breaksAt == 0) return false;
    const Side1Tally tally = tallyOfSide1(battle);
    return static_cast<double>(tally.left) <= static_cast<double>(tally.sent) * (1 - battle.plan->breaksAt);
}

void checkVictory(Battle& battle) {
    if (battle.over) return;
    const Goal& goal = battle.goal;
    for (const int side : {0, 1}) {
        const bool hasNamedGroup = side == 0 && battle.plan && battle.plan->sideBySide; // his allies do not fight on without the player
        const bool canFight = std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == side && isFighting(unit) && !kindOf(unit).air && !(hasNamedGroup && unit.isAllied); }); // drones alone hold nothing
        if (side == 0 && haveLeft(battle)) battle.over = mayLeave(battle) ? Verdict{0, Ending::Away} : Verdict{1, Ending::Retreat};
        else if (!canFight && (side == 0 || (stillToCome(battle) == 0 && !isHitOpen(battle)))) battle.over = {1 - side, Ending::Wiped};
        else if (side == 1 && !isHitOpen(battle) && hasBroken(battle)) battle.over = {0, Ending::Broken};
        else if (goal.win[indexOf(side)] && battle.hold[indexOf(side)] >= goal.win[indexOf(side)] && !canGetOut(battle)) battle.over = {side, Ending::Goal};
    }
    if (battle.over || battle.turn <= goal.limit) return;
    if (hasTask(battle)) { // then the ground does not count
        battle.over = isTaskDone(battle) ? Verdict{0, Ending::Away} : Verdict{1, Ending::Time};
        return;
    }
    const int better = standing(battle, 0) >= standing(battle, 1) ? 0 : 1;
    battle.over = {goal.holder.value_or(better), Ending::Time};
}

// ── Orders as data ──

std::optional<Outcome> applyOrder(Battle& battle, const Order& order) { return battle.over ? std::nullopt : std::visit(Dispatcher(battle), order); }

bool replay(Battle& battle, std::span<const Order> orders) {
    return std::ranges::all_of(orders, [&](const Order& order) { return applyOrder(battle, order).has_value(); });
}

} // namespace kombat
