#include "Kombat/Weather.h"
#include "Rules.h"

namespace kombat {
namespace {

/** One of the sixteen directions of a step, which keep the reach round. */
struct Direction {
    int di, dj;    // cells across and down
    double length; // in cells
};
constexpr Direction DIRS[] = {
    {1, 0, 1}, {-1, 0, 1}, {0, 1, 1}, {0, -1, 1},
    {1, 1, 1.414}, {1, -1, 1.414}, {-1, 1, 1.414}, {-1, -1, 1.414},
    {2, 1, 2.236}, {2, -1, 2.236}, {-2, 1, 2.236}, {-2, -1, 2.236}, {1, 2, 2.236}, {1, -2, 2.236}, {-1, 2, 2.236}, {-1, -2, 2.236},
};

Grid<float> makeTolls(const Map& map, Drive drive, bool swims) {
    const double slopeWeight = drive == Drive::Foot ? 1 : 1.8;
    Grid<float> tolls(1);
    if (drive == Drive::Air) return tolls;
    for (int cell = 0; cell < tolls.CELLS; cell++) {
        const Ground under = map.kinds[cell];
        tolls[cell] = static_cast<float>(under == Ground::Water && swims ? SWIM_TOLL : TOLL[drive][under] * (1 + static_cast<double>(map.steep[cell]) * slopeWeight));
    }
    return tolls;
}

/** Cost of a straight line between two points, or NO_WAY if something is in the way. */
double legCost(const Grid<float>& tolls, Point a, Point b) {
    const double dx = b.x - a.x, dz = b.z - a.z, length = math::hypot(dx, dz), samples = std::max(1.0, std::ceil(length / LEG_STEP));
    double sum = 0;
    for (double i = 0; i < samples; i++) {
        const double t = (i + .5) / samples, toll = tolls[cellAt({a.x + dx * t, a.z + dz * t})];
        if (toll == 0) return NO_WAY;
        sum += toll;
    }
    return sum * length / samples;
}

// ── How far a unit can get ──

/** Close every cell that a visible enemy stands on, so that one tank can hold a bridge. */
void closeCellsOfEnemies(const Battle& battle, const Unit& unit, double limit, Grid<float>& tolls) {
    const int start = cellAt(unit);
    for (const Unit& enemy : battle.units) {
        const double radius = (kindOf(enemy).size + kindOf(unit).size) * .9;
        if (enemy.side == unit.side || enemy.hasGivenUp || kindOf(enemy).air || gap(enemy, unit) > limit * 2 + radius || !seen(battle, unit.side, enemy)) continue;
        for (double z = enemy.z - radius; z <= enemy.z + radius; z += 2) {
            for (double x = enemy.x - radius; x <= enemy.x + radius; x += 2) {
                const int cell = cellAt({x, z});
                if (cell != start && gap(cellCentre(cell), enemy) < radius) tolls[cell] = 0;
            }
        }
    }
}

/** Nobody leaves the part of the map that is fought over. */
void closeCellsOutside(const Battle& battle, Grid<float>& tolls) {
    if (!battle.plan || !battle.plan->area) return;
    for (int cell = 0; cell < tolls.CELLS; cell++) {
        if (!isInArea(battle, cellCentre(cell))) tolls[cell] = 0;
    }
}

/** Nothing slows a drone, so its reach is a plain circle. */
void flyingReach(int start, Reach& reach) {
    const int startI = start % GX, startJ = start / GX, radius = static_cast<int>(std::ceil(reach.limit / CELL));
    for (int j = std::max(0, startJ - radius); j <= std::min(GZ - 1, startJ + radius); j++) {
        for (int i = std::max(0, startI - radius); i <= std::min(GX - 1, startI + radius); i++) {
            const double distance = math::hypot(i - startI, j - startJ) * CELL;
            if (distance > reach.limit) continue;
            reach.cost[j * GX + i] = static_cast<float>(distance);
            reach.from[j * GX + i] = start;
        }
    }
    reach.cost[start] = 0;
    reach.from[start] = -1;
}

/** Would a step from cell (i, j) cut the corner of something solid? */
bool cutsCorner(const Grid<float>& tolls, int i, int j, Direction step) {
    const auto isClosed = [&](int di, int dj) { return tolls[(j + dj) * GX + i + di] == 0; };
    const auto [di, dj, length] = step;
    if (di == 0 || dj == 0) return false;
    const bool isDiagonal = std::abs(di) == std::abs(dj);
    if (isDiagonal) return isClosed(di, 0) || isClosed(0, dj);
    return isClosed(di / 2, dj / 2) || isClosed(di > 0 ? 1 : -1, dj > 0 ? 1 : -1);
}

/** Spread outwards from the start, cheapest cells first (Dijkstra, sorted into bins 2 m wide). */
void drivingReach(int start, Reach& reach) {
    std::vector<std::vector<int>> bins(static_cast<std::size_t>(std::max(0.0, reach.limit) / 2) + 1);
    const auto binOf = [](double cost) { return static_cast<std::size_t>(cost / 2); };
    bins[0].push_back(start);
    reach.cost[start] = 0;
    for (std::size_t bin = 0; bin < bins.size(); bin++) {
        for (std::size_t next = 0; next < bins[bin].size(); next++) { // the bin can grow meanwhile
            const int cell = bins[bin][next], i = cell % GX, j = cell / GX;
            const double here = reach.cost[cell], toll = reach.toll[cell] == 0 ? 1 : reach.toll[cell];
            if (binOf(here) != bin) continue; // a cheaper way was found since this was noted down
            for (const Direction step : DIRS) {
                const int toI = i + step.di, toJ = j + step.dj, to = toJ * GX + toI;
                if (toI < 0 || toJ < 0 || toI >= GX || toJ >= GZ || reach.toll[to] == 0) continue;
                const double total = here + step.length * CELL * (toll + reach.toll[to]) / 2;
                if (total > reach.limit || total >= reach.cost[to] - .01 || cutsCorner(reach.toll, i, j, step)) continue;
                reach.cost[to] = static_cast<float>(total);
                reach.from[to] = cell;
                bins[binOf(total)].push_back(to);
            }
        }
    }
}

// ── The path there ──

/** Is a place too close to another unit for this one to stop there? Drones only crowd drones. Enemies that its side does not see count only `withHidden`. */
bool crowdedBy(const Battle& battle, const Unit& unit, Point at, bool withHidden) {
    const UnitKind& kind = kindOf(unit);
    return std::ranges::any_of(battle.units, [&](const Unit& other) {
        return &other != &unit && kindOf(other).air == kind.air && gap(other, at) < kindOf(other).size + kind.size && (withHidden || seen(battle, unit.side, other));
    });
}

constexpr double SHORTEST = 1.5; // metres that are worth a move

/** The cell to head for: the one asked for, or else the nearest one the unit can reach and stop in. */
std::optional<int> nearestStop(const Battle& battle, const Unit& unit, const Reach& reach, Point to) {
    const int wanted = cellAt(to);
    const bool withHidden = battle.rules != RuleSet::Pc; // on the PC a path does not turn aside for an enemy whom nobody sees: that would tell where he is
    if (reach.cost[wanted] <= reach.limit && !crowdedBy(battle, unit, to, withHidden)) return wanted;
    std::optional<int> best;
    double bestDistance = NO_WAY;
    for (int cell = 0; cell < reach.cost.CELLS; cell++) {
        if (reach.cost[cell] > reach.limit) continue;
        const Point centre = cellCentre(cell);
        const double dx = centre.x - to.x, dz = centre.z - to.z, distance = dx * dx + dz * dz;
        if (distance < bestDistance && !crowdedBy(battle, unit, centre, withHidden)) {
            bestDistance = distance;
            best = cell;
        }
    }
    return best;
}

/** A few metres straight ahead, for which the cells are too coarse. The phone game has no such steps. */
std::optional<Route> shortStep(const Battle& battle, const Unit& unit, const Reach& reach, Point to) {
    constexpr double SHORT = 1.5 * CELL; // the furthest that two places in one cell can be apart
    if (battle.rules != RuleSet::Pc || gap(unit, to) < SHORTEST || gap(unit, to) > SHORT || crowdedBy(battle, unit, to, false)) return std::nullopt;
    const double cost = legCost(reach.toll, unit, to);
    return cost > reach.limit ? std::nullopt : std::optional(Route{{unit, to}, cost});
}

/** Replace a winding path over cell centres by the longest straight legs that cost no more. */
Route straighten(const std::vector<Point>& points, const std::vector<int>& cells, const Reach& reach) {
    constexpr std::size_t LOOK_AHEAD = 60;
    std::vector<double> costTo = {0};
    for (std::size_t i = 1; i < points.size(); i++) costTo.push_back(costTo[i - 1] + legCost(reach.toll, points[i - 1], points[i]));
    Route straight{{points[0]}, 0};
    for (std::size_t i = 0; i < points.size() - 1;) {
        std::size_t j = std::min(points.size() - 1, i + LOOK_AHEAD);
        double leg = NO_WAY;
        for (; j > i + 1; j--) {
            leg = legCost(reach.toll, points[i], points[j]);
            if (leg < NO_WAY / 10 && leg <= (costTo[j] - costTo[i]) * STRAIGHTEN + .5) break;
        }
        if (j == i + 1) leg = costTo[j] - costTo[i];
        if (leg > NO_WAY / 10) leg = static_cast<double>(reach.cost[cells[j]]) - reach.cost[cells[i]]; // brushes a corner between two open cells
        straight.cost += leg;
        straight.points.push_back(points[j]);
        i = j;
    }
    return straight;
}

// ── Carrying out a move ──

constexpr double STRAY_SHARE = .35, STRAY_LIMIT = 45; // at worst a hurt driver is off by this share of the way, or these metres
constexpr double DRIFT = .5;                          // less to the side than along the way
constexpr double STRAYED = 5;                         // metres that are worth a remark

struct Walked {
    std::vector<Point> points;
    std::optional<event::Note> stopped; // what to tell the player if it stopped early
};

/** Walk the path and stop early if a new enemy comes into view or an enemy is in the way. Nothing if the unit cannot move at all. */
std::optional<Walked> walk(const Battle& battle, const Unit& unit, const std::vector<Point>& path, const Known& known) {
    if (kindOf(unit).air) return Walked{path, {}};
    const auto isBlockedAt = [&](Point at) {
        return std::ranges::any_of(battle.units, [&](const Unit& enemy) {
            const double distance = gap(enemy, at);
            return enemy.side != unit.side && !enemy.hasGivenUp && !kindOf(enemy).air && distance < (kindOf(enemy).size + kindOf(unit).size) * .85 && distance < gap(enemy, unit);
        });
    };
    const auto findsHiddenFrom = [&](Point at) {
        return std::ranges::any_of(battle.units, [&](const Unit& enemy) { return enemy.side != unit.side && isFighting(enemy) && !known.contains(enemy.id) && spotsFrom(battle, unit, at, enemy); });
    };
    const Grid<float>& tolls = tollsFor(*battle.map, kindOf(unit));
    std::vector<Point> points = {path[0]};
    std::optional<std::vector<Point>> lastStop; // path up to the last place it could stand
    for (std::size_t leg = 1; leg < path.size(); leg++) {
        const Point a = path[leg - 1], b = path[leg];
        const int steps = std::max(1, static_cast<int>(std::ceil(math::hypot(b.x - a.x, b.z - a.z) / WALK_STEP)));
        for (int step = 1; step <= steps; step++) {
            const Point at = {a.x + (b.x - a.x) * step / steps, a.z + (b.z - a.z) * step / steps};
            if (isBlockedAt(at)) return lastStop ? std::optional(Walked{*lastStop, event::Note::WayBlocked}) : std::nullopt;
            if (tolls[cellAt(at)] == 0 || crowded(battle, unit, at)) continue;
            lastStop = points;
            lastStop->push_back(at);
            const bool looks = step % 2 == 0 || step == steps, hasArrived = step == steps && leg == path.size() - 1;
            if (looks && !hasArrived && findsHiddenFrom(at)) return Walked{*lastStop, event::Note::Contact};
        }
        points.push_back(b);
    }
    return Walked{points, {}};
}

/** Where a unit really goes. A hurt driver stops short, rolls past, or drifts off the line. */
Point steered(std::uint32_t& rng, const Unit& unit, Point to) {
    const double stray = strayOf(unit, to), distance = gap(unit, to);
    if (stray == 0 || distance == 0) return to;
    const double along = (random(rng) * 2 - 1) * stray, aside = (random(rng) * 2 - 1) * stray * DRIFT;
    const double dx = (to.x - unit.x) / distance, dz = (to.z - unit.z) / distance;
    return {std::clamp(to.x + dx * along - dz * aside, 1.0, MW - 1), std::clamp(to.z + dz * along + dx * aside, 1.0, MH - 1)};
}

double pathCost(const Grid<float>& tolls, const std::vector<Point>& points) {
    double cost = 0;
    for (std::size_t i = 1; i < points.size(); i++) cost += legCost(tolls, points[i - 1], points[i]);
    return cost;
}

} // namespace

const Grid<float>& tollsFor(const Map& map, const UnitKind& kind) { return map.tolls[kind.swims ? 1 : 0][kind.drive]; }

void fillTolls(Map& map) {
    for (const bool swims : {false, true}) {
        for (const Drive drive : {Drive::Track, Drive::Wheel, Drive::Foot, Drive::Air}) map.tolls[swims ? 1 : 0][drive] = makeTolls(map, drive, swims);
    }
}

// ── A driver who is hurt ──

Refusal whyNoDriving(const Unit& unit) {
    if (unit.faults[Fault::Drive]) return Refusal::Immobilised;
    if (unit.waits) return Refusal::HasToWait;
    return isManned(unit, Station::Drive) ? Refusal::Allowed : Refusal::NobodyDrives;
}

double strayOf(const Unit& unit, Point to) { return troubleAt(unit, Station::Drive) * std::min(STRAY_LIMIT, gap(unit, to) * STRAY_SHARE); }

bool crowded(const Battle& battle, const Unit& unit, Point at) { return crowdedBy(battle, unit, at, true); }

Reach flood(const Battle& battle, const Unit& unit, double limit) {
    const UnitKind& kind = kindOf(unit);
    Reach reach{Grid<float>(static_cast<float>(NO_WAY)), Grid<int>(-1), tollsIn(battle, kind), limit};
    if (kind.air) {
        flyingReach(cellAt(unit), reach);
    } else {
        closeCellsOfEnemies(battle, unit, limit, reach.toll);
        closeCellsOutside(battle, reach.toll);
        drivingReach(cellAt(unit), reach);
    }
    return reach;
}

std::optional<Route> route(const Battle& battle, const Unit& unit, const Reach& reach, Point to) {
    if (std::optional<Route> step = shortStep(battle, unit, reach, to)) return step;
    const std::optional<int> goal = nearestStop(battle, unit, reach, to);
    if (!goal) return std::nullopt;
    std::vector<int> cells;
    for (int cell = *goal; cell >= 0; cell = reach.from[cell]) cells.push_back(cell);
    std::ranges::reverse(cells);
    std::vector<Point> points;
    for (const int cell : cells) points.push_back(cellCentre(cell));
    points.front() = unit;
    if (*goal == cellAt(to) && points.size() > 1) points.back() = to;
    Route path = straighten(points, cells, reach);
    if (path.points.size() < 2 || gap(path.points.back(), unit) < SHORTEST) return std::nullopt;
    path.cost = std::min(path.cost, reach.limit);
    return path;
}

std::optional<Outcome> doMove(Battle& battle, Unit& unit, Point to, std::optional<Shape> shape) {
    if (shape && unit.men.empty()) return std::nullopt;
    if (battle.over || !isActive(battle, unit) || !isPoint(to) || !isInArea(battle, to) || unit.left < MIN_MOVE) return std::nullopt;
    if (whyNoDriving(unit) != Refusal::Allowed) return std::nullopt;
    const Reach reach = flood(battle, unit, unit.left);
    std::uint32_t dice = battle.rng; // rolled for good only if the order is carried out
    const Point aim = steered(dice, unit, to);
    std::optional<Route> path = route(battle, unit, reach, aim);
    if (!path) path = route(battle, unit, reach, to);
    if (!path) return std::nullopt;
    const Known known = knownEnemies(battle, unit.side);
    const std::optional<Walked> walked = walk(battle, unit, path->points, known);
    if (!walked) return std::nullopt;

    battle.rng = dice;
    battle.orders.push_back(order::Move{unit.id, to, shape});
    unit.sector.reset();
    noteEscort(battle, unit);
    const auto& [planned, stopped] = *walked;
    Action action;
    std::vector<Point> points = planned;
    const double left = unit.left;
    if (battle.rules == RuleSet::Pc && !kindOf(unit).air) points = runGauntlet(battle, unit, planned, action);
    else action.events.push_back(event::Moved{unit.id, planned});
    if (!isOnField(battle, unit)) {
        checkVictory(battle);
        return Outcome{std::move(action.events), true};
    }

    const Point end = points.back(), before = points[points.size() - 2];
    const bool isHalted = points.back().x != planned.back().x || points.back().z != planned.back().z;
    const double spent = stopped || isHalted ? std::min(pathCost(tollsIn(battle, kindOf(unit)), points), path->cost) : path->cost;
    unit.x = end.x;
    unit.z = end.z;
    unit.face = math::atan2(end.x - before.x, before.z - end.z);
    if (!unit.men.empty()) placeSquad(*battle.map, unit, end, guardFace(battle, unit, end), shape.value_or(unit.shape)); // everyone finds his place
    unit.left = left; // the way was as long as it looked before he was shot at
    spendMetres(unit, spent);
    noteWalk(battle, unit, spent);
    unit.moved = true;
    unit.hasLeftTracks |= detailsOf(battle.conditions.weather).showsTracks && isSoldier(unit);
    if (kindOf(unit).air && losesControl(battle, unit, action)) return Outcome{std::move(action.events), true};
    bringAlong(battle, unit, action);
    leadAlong(battle, unit, points, action);
    carryRiders(battle, unit, action);
    guide(battle);
    findThreads(battle);

    const bool wasShotAt = std::ranges::any_of(action.events, [](const Event& event) { return std::holds_alternative<event::Shot>(event); });
    Outcome outcome{std::move(action.events)};
    if (gap(aim, to) > STRAYED && !isHalted) outcome.events.push_back(event::Said{event::Note::Strayed, unit.id, {}});
    if (stopped && !isHalted) outcome.events.push_back(event::Said{*stopped, unit.id, {}});
    outcome.revealed = wasShotAt || findsNewEnemy(battle, unit.side, known);
    if (wasShotAt) checkVictory(battle);
    return outcome;
}

} // namespace kombat
