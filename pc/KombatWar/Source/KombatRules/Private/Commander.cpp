// Everything is weighed in one currency: how much of whose worth is won or lost.
// The computer knows only what its side can see, with one exception: a howitzer that fired gives away roughly where it is.
#include <iterator>
#include <utility>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double RECKLESS = .12, CAREFUL = .9; // weight of the danger to the worst soldiers and to the best
constexpr double SOLDIER_PRIZE = .6;           // a soldier alone does not hold a village
constexpr double KEPT_BACK = 6;                // points that a careful soldier has left after walking
constexpr double HOPELESS = .75; // trouble at the gun or the wheel that is worth a turn to end
constexpr double CREWMAN = .2; // share of a vehicle's worth that one of its crew stands for

/** What an order for one unit is weighed with. `foes` are the enemies in sight, and `known` their ids. */
struct Situation {
    Battle& battle;
    const std::vector<const Unit*>& foes;
    const Known& known;
};

/** A weapon, what to aim it at, and what that is worth. */
struct Shot {
    double value = 0;
    Weapon weapon; // as it is fired, see inMode()
    Target target;
};

double worthOf(const Unit& unit) { return kindOf(unit).worth; }

std::vector<const Unit*> onTheGround(const std::vector<const Unit*>& units) {
    std::vector<const Unit*> grounded;
    std::ranges::copy_if(units, std::back_inserter(grounded), [](const Unit* unit) { return !kindOf(*unit).air; });
    return grounded;
}

// ── What is a shot worth? ──

/** Worth of losing so many soldiers or so much of the hull. Finishing a vehicle off counts extra. */
double worthOfLoss(const Unit& unit, double amount) {
    const double share = unit.men.empty() ? amount / kindOf(unit).hp * (amount >= unit.hp ? 1.6 : 1) : amount / static_cast<double>(unit.men.size());
    return share * worthOf(unit);
}

/** Nothing if the shot is not allowed. */
std::optional<double> valueOf(const Situation& now, const Unit& unit, const Weapon& weapon, const Target& target) {
    const Expected expected = expectedResult(now.battle, unit, weapon, target, &now.known);
    if (expected.why != Refusal::Allowed) return std::nullopt;
    const bool hitsHull = expected.dmg > 0;
    double value = 0;
    if (hitsHull) value += *expected.p * worthOfLoss(*target.unit, std::min(target.unit->hp, expected.dmg * expected.shots));
    if (expected.kill > 0) value += expected.kill * worthOfLoss(*target.unit, target.unit->hp);
    if (expected.inside > 0) value += expected.inside * CREWMAN * worthOf(*target.unit);
    if (expected.men > 0) value += worthOfLoss(*target.unit, expected.men);
    const double blastOdds = weapon.scatter > 10 ? .55 : expected.p.value_or(.9);
    for (const auto [foe, amount] : expected.foes) {
        if (!(foe == target.unit && hitsHull)) value += worthOfLoss(*foe, amount) * blastOdds;
    }
    for (const auto [friendly, amount] : expected.own) value -= 2 * worthOfLoss(*friendly, amount);
    if (weapon.suicide) value -= worthOf(unit) * .5;
    if (weapon.ammo) value -= weapon.ammo <= 2 ? .8 : .25; // save the few missiles for what deserves them
    return value;
}

/** What a soldier's points are worth who can fire this often: the first burst counts most. */
double worthOfVolleys(const Unit& unit, const Weapon& weapon) {
    if (!usesPoints(unit) || weapon.ammo || !weapon.points) return 1;
    constexpr double SUM[] = {1, 1, 1.7, 2.2, 2.5};
    return SUM[std::min<std::size_t>(static_cast<std::size_t>(unit.points / weapon.points), std::size(SUM) - 1)];
}

/** Best weapon and target from where the unit stands, if anything is worth it. */
std::optional<Shot> bestShot(const Situation& now, const Unit& unit, WeaponSlot slot) {
    std::vector<bool> inView;
    for (const Unit* foe : now.foes) inView.push_back(hasLine(now.battle, unit, *foe));
    std::optional<Shot> best;
    const auto consider = [&](const Weapon& weapon, const Target& target, double share) {
        const std::optional<double> value = valueOf(now, unit, weapon, target);
        if (value && *value * share > (best ? best->value : WORTH_FIRING)) best = Shot{*value * share, weapon, target};
    };
    for (const Weapon& weapon : kindOf(unit).weapons) {
        const bool canSnap = hasMode(weapon, FireMode::Snap) && whyNoWeapon(unit, inMode(weapon, FireMode::Snap)) == Refusal::Allowed;
        if (weapon.slot != slot || weapon.clouds || (whyNoWeapon(unit, weapon) != Refusal::Allowed && !canSnap)) continue;
        for (std::size_t i = 0; i < now.foes.size(); i++) {
            const Unit& foe = *now.foes[i];
            if ((weapon.need == Need::Los && !inView[i]) || gap(unit, foe) > weapon.range + .5) continue;
            if (!usesPoints(unit)) consider(weapon, foe, 1);
            else {
                for (const FireMode mode : {FireMode::Burst, FireMode::Snap, FireMode::Aimed}) {
                    if (!hasMode(weapon, mode)) continue;
                    const Weapon way = inMode(weapon, mode);
                    if (canPay(unit, way.points)) consider(way, foe, worthOfVolleys(unit, way));
                }
            }
            if (weapon.area && !kindOf(foe).air) consider(weapon, Point(foe), .98); // aiming at the ground beside a squad never misses outright
        }
    }
    return best;
}

/** What the unit's main weapon could do from here once it has its action back. */
double nextShotValue(const Situation& now, Unit& unit) {
    const bool hasAction = std::exchange(unit.main, true);
    const double points = std::exchange(unit.points, pointsAt(unit.skill));
    const std::optional<Shot> shot = bestShot(now, unit, WeaponSlot::Main);
    unit.main = hasAction;
    unit.points = points;
    return shot ? shot->value : 0;
}

// ── How dangerous is a place? ──

/** Share of `unit` that one of `foe`'s weapons could destroy in one turn, given a clear shot. */
double menaceOf(const Battle& battle, const Weapon& weapon, const Unit& foe, const Unit& unit) {
    const double chance = hitChance(battle, foe, weapon, unit), rounds = weapon.perMan > 0 ? alive(foe) * weapon.perMan : weapon.shots;
    if (!kindOf(unit).inf) return chance * hullHit(battle, foe, weapon, unit, plateOf(foe, unit, weapon)) * rounds / unit.hp;
    if (weapon.perMan > 0) return alive(foe) * weapon.perMan * .8 * chance / alive(unit);
    if (weapon.blast) return weapon.blast->severe / 40 * (1 - coverOf(*battle.map, unit, weapon.airburst, nullptr) * .85) * weapon.acc;
    return chance * weapon.shots * .8 / alive(unit);
}

/** The same for the worst of them. */
double menace(const Battle& battle, const Unit& foe, const Unit& unit) {
    const double distance = gap(foe, unit);
    double worst = 0;
    for (const Weapon& weapon : kindOf(foe).weapons) {
        if (weapon.slot != WeaponSlot::Main || weapon.clouds || weapon.suicide || weapon.arc || whyNoMatch(weapon, kindOf(unit)) != Refusal::Allowed) continue;
        if (distance <= weapon.range && distance >= weapon.min) worst = std::max(worst, menaceOf(battle, weapon, foe, unit));
    }
    return std::min(1.0, worst);
}

/** Has an enemy on the ground, closer than this, a clear line to the unit? */
bool isWatched(const Situation& now, const Unit& unit, double within) {
    return std::ranges::any_of(now.foes, [&](const Unit* foe) { return !kindOf(*foe).air && gap(*foe, unit) < within && hasLine(now.battle, *foe, unit); });
}

// ── Smoke ──

/** Where to aim smoke so that it lands between a unit and the foe that threatens it. */
Point screenPoint(const Weapon& weapon, Point unit, Point foe) {
    const double distance = gap(unit, foe), ahead = weapon.throwTo > 0 ? weapon.throwTo : std::min(weapon.still ? 70.0 : 28.0, distance / 2), t = ahead / distance;
    return {unit.x + (foe.x - unit.x) * t, unit.z + (foe.z - unit.z) * t};
}

/** An enemy with a clear shot at a unit, and what that is expected to cost. */
struct Threat {
    Unit* victim = nullptr;
    const Unit* foe = nullptr;
    double loss = 0;
};

/** Launchers and hand grenades cover the unit itself; artillery smoke covers its friends. */
std::vector<Threat> threatsTo(const Situation& now, Unit& unit, const Weapon& smoke) {
    std::vector<Threat> threats;
    const auto add = [&](Unit& victim) {
        for (const Unit* foe : now.foes) {
            if (!kindOf(*foe).air && hasLine(now.battle, *foe, victim)) threats.push_back({&victim, foe, menace(now.battle, *foe, victim) * worthOf(victim) * (.5 + health(victim) / 2)});
        }
    };
    if (!smoke.still) {
        add(unit);
    } else {
        for (Unit& other : now.battle.units) {
            if (other.side == unit.side && &other != &unit && !kindOf(other).air) add(other);
        }
    }
    return threats;
}

/** What the clouds of a smoke weapon save by taking away the enemy's view. */
double savedBy(const Battle& battle, const std::vector<Point>& spots, const Weapon& weapon, const std::vector<Threat>& threats) {
    std::vector<Smoke> smokes;
    for (const Point spot : spots) smokes.push_back({spot, weapon.cloudR, SMOKE_ROUNDS});
    const Field screened(*battle.map, smokes);
    double saved = 0;
    for (const auto [victim, foe, loss] : threats) saved += hasLine(screened, *foe, *victim) ? 0 : loss;
    return saved;
}

/** Best smoke screen, unless the shots it would spoil are worth more than the danger it takes away. */
std::optional<Shot> smokePlan(const Situation& now, Unit& unit) {
    const auto weapon = std::ranges::find_if(kindOf(unit).weapons, [&](const Weapon& other) { return other.clouds && whyNoWeapon(unit, other) == Refusal::Allowed; });
    if (weapon == kindOf(unit).weapons.end()) return std::nullopt;
    const std::vector<Threat> threats = threatsTo(now, unit, *weapon);
    const std::vector<const Unit*> grounded = onTheGround(now.foes);
    const Situation onGround{now.battle, grounded, now.known};
    std::optional<Shot> best;
    for (const auto [victim, foe, loss] : threats) {
        if (loss < .8 || gap(*victim, *foe) < 60) continue;
        const Point aim = screenPoint(*weapon, *victim, *foe);
        if (weapon->throwTo == 0 && whyNoShot(now.battle, unit, *weapon, aim) != Refusal::Allowed) continue;
        const double value = savedBy(now.battle, cloudSpots(*victim, *weapon, aim), *weapon, threats) - .6 * nextShotValue(onGround, *victim);
        if (value > (best ? best->value : 1)) best = Shot{value, *weapon, aim};
    }
    return best;
}

// ── Where to go ──

/** Must this side take the goal now, whatever it costs? */
bool isPressing(const Battle& battle, int side) {
    const Goal& goal = battle.goal;
    const auto enemy = static_cast<std::size_t>(1 - side);
    return (goal.win[enemy] > 0 && battle.hold[enemy] >= goal.win[enemy] - 2) || (battle.turn > goal.limit - 9 && goal.holder != side);
}

/** The place a unit is drawn towards. */
Point destination(const Battle& battle, const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    const Goal& goal = battle.goal;
    const double forward = unit.side ? 1 : -1; // side 0 starts at the bottom and attacks up the map
    if (unit.isAllied && battle.call && !kind.air) return battle.call->at;
    if (unit.guards) return *unit.guards;
    if (unit.kind == KindId::Lancet) { // hunts howitzers, as the real one does
        const auto gun = std::ranges::find_if(battle.units, [&](const Unit& other) { return other.side != unit.side && isGun(kindOf(other)) && other.loud; });
        if (gun != battle.units.end()) return {gun->x, gun->z - forward * 150};
    }
    if (kind.high) return {goal.x, goal.z - forward * kind.post};
    if (kind.air) return {goal.x + (unit.x < 500 ? -150 : 150), goal.z - forward * 60};
    const bool hasFlownAll = kind.drones && unit.drones == 0;
    if (kind.post > 0 && !hasFlownAll) return {std::clamp(unit.x, goal.x - 120, goal.x + 120), goal.z - forward * kind.post};
    return isGun(kind) ? Point{500, unit.side ? 100.0 : 1300.0} : Point(goal);
}

/** Places along the trenches within reach, since random picks often miss something so narrow. */
void addTrenchSpots(const Map& map, const Unit& unit, std::vector<Point>& spots) {
    for (const std::vector<Point>& line : map.trenches) {
        for (std::size_t i = 1; i < line.size(); i++) {
            const Point a = line[i - 1], b = line[i];
            for (const double t : {.05, .35, .65, .95}) {
                const Point spot = {a.x + (b.x - a.x) * t, a.z + (b.z - a.z) * t};
                if (gap(spot, unit) < unit.left) spots.push_back(spot);
            }
        }
    }
}

/** Places for a single soldier behind walls and other solid things within reach. */
void addCoverSpots(const Map& map, const Unit& unit, std::vector<Point>& spots) {
    constexpr std::size_t MOST = 40;
    std::vector<Point> near;
    for (const std::vector<WallPost>& wall : map.shelter.wallPosts) {
        if (gap(wall[0], unit) > unit.left + 40) continue;
        for (std::size_t i = 0; i < wall.size(); i += 2) {
            if (gap(wall[i], unit) < unit.left) near.push_back(wall[i]);
        }
    }
    const std::size_t step = near.size() / MOST + 1;
    for (std::size_t i = 0; i < near.size(); i += step) spots.push_back(near[i]);
}

/** Places with a shot at the side or rear of an enemy vehicle. */
void addFlanks(const std::vector<const Unit*>& foes, std::vector<Point>& spots) {
    for (const Unit* foe : foes) {
        if (kindOf(*foe).inf || kindOf(*foe).air) continue;
        for (const double angle : {1.6, -1.6, 2.7}) {
            for (const double r : {110, 220}) spots.push_back({foe->x + math::sin(foe->face + angle) * r, foe->z - math::cos(foe->face + angle) * r});
        }
    }
}

/** A spiral of places all round, with extra ones that suit the unit. */
std::vector<Point> candidates(const Situation& now, const Unit& unit) {
    constexpr int COUNT = 56;
    const UnitKind& kind = kindOf(unit);
    const double radius = unit.left * (kind.air ? 1 : kind.drive == Drive::Wheel ? 1.8 : 1.35); // roads take a unit further than its metres
    std::vector<Point> spots;
    for (int i = 0; i < COUNT; i++) {
        const double angle = i * 2.4 + (unit.side ? math::HALF_TURN : 0), r = std::sqrt((i + 1.0) / COUNT) * radius;
        spots.push_back({unit.x + math::cos(angle) * r, unit.z + math::sin(angle) * r});
    }
    if (kind.inf) addTrenchSpots(*now.battle.map, unit, spots);
    if (isSoldier(unit)) addCoverSpots(*now.battle.map, unit, spots);
    else if (!kind.air && !isGun(kind)) addFlanks(now.foes, spots);
    for (Point& spot : spots) spot = {std::clamp(spot.x, 8.0, MW - 8), std::clamp(spot.z, 8.0, MH - 8)};
    return spots;
}

/** What the computer wants of a unit's next place. */
struct Wish {
    Point goal;
    double prize = 0; // for standing at the battle's goal
    double fear = 0;  // weight of the danger there
    bool wary = false;
};

Wish wishFor(const Situation& now, const Unit& unit) {
    const Battle& battle = now.battle;
    const UnitKind& kind = kindOf(unit);
    const bool isUrgent = isPressing(battle, unit.side);
    const bool isHeldByFriend = std::ranges::any_of(battle.units, [&](const Unit& other) {
        return &other != &unit && other.side == unit.side && !kindOf(other).air && gap(other, battle.goal) < battle.goal.r;
    });
    // Vehicles wait short of the goal until someone has found the enemy.
    const bool isWary = !kind.air && !kind.inf && !isGun(kind) && battle.turn < 4 && onTheGround(now.foes).empty();
    double fear = isUrgent ? .35 : .6;
    if (isSoldier(unit)) fear = unit.skill <= CONSCRIPT ? RECKLESS : unit.skill >= SEASONED ? CAREFUL : fear; // conscripts are sent straight on
    const double pull = isSoldier(unit) ? SOLDIER_PRIZE : 1;
    return {destination(battle, unit), (isHeldByFriend ? 1.0 : 3.0) * (isUrgent ? 2 : 1) * (unit.guards ? 0 : pull), fear, isWary && !unit.guards};
}

double dangerTo(const Situation& now, const Unit& unit) {
    const auto canHurt = [&](const Unit& foe) {
        const bool isAirDefence = std::ranges::any_of(kindOf(foe).weapons, &Weapon::antiAir);
        return !kindOf(foe).air && (!kindOf(unit).air || isAirDefence);
    };
    double danger = 0;
    for (const Unit* foe : now.foes) {
        if (canHurt(*foe) && gap(*foe, unit) < 750 && hasLine(now.battle, *foe, unit)) danger += menace(now.battle, *foe, unit);
    }
    return danger;
}

/** Cover from the nearest enemy, or from the enemy's side of the map as long as nobody is in sight. */
double shelterAt(const Situation& now, const Unit& unit) {
    const Unit* nearest = nullptr;
    for (const Unit* foe : now.foes) {
        if (!kindOf(*foe).air && (!nearest || gap(*foe, unit) < gap(*nearest, unit))) nearest = foe;
    }
    return coverFrom(*now.battle.map, unit, nearest ? Point(*nearest) : Point{unit.x, unit.side ? unit.z + 200 : unit.z - 200});
}

/** How good is it to be where the unit stands now? */
double rateSpot(const Situation& now, const Unit& unit, const Wish& wish, bool mayFire) {
    const Battle& battle = now.battle;
    const UnitKind& kind = kindOf(unit);
    const double stride = unit.guards ? 40 : isSoldier(unit) ? 60 : kind.inf ? 130 : 170; // metres that are worth as much as one point
    double value = -std::max(wish.wary ? 240.0 : 0.0, gap(unit, wish.goal)) / stride;
    const bool canTakeGoal = !kind.air && kind.post == 0 && !isGun(kind) && !wish.wary;
    if (canTakeGoal && gap(unit, battle.goal) < battle.goal.r) value += wish.prize;
    if (isSoldier(unit)) value += shelterAt(now, unit) * 1.5;
    else if (kind.inf) value += coverOf(*battle.map, unit) * 2;
    else if (hides(*battle.map, unit) > 0) value += .3;
    if (usesPoints(unit) && unit.skill >= REGULAR && unit.points >= KEPT_BACK) value += .3; // time to look around, which conscripts are not given
    if (mayFire) {
        const std::optional<Shot> main = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt, bonus = unit.bonus ? bestShot(now, unit, WeaponSlot::Bonus) : std::nullopt;
        value += (main ? main->value * 1.3 : 0) + (bonus ? bonus->value : 0);
    }
    return value - std::min(dangerTo(now, unit), 1.3) * worthOf(unit) * wish.fear;
}

/** Stands a unit somewhere else for a moment, and puts it back when it goes out of scope. */
class Tryout {
public:
    Tryout(const Situation& now, Unit& tried, Point at, double cost)
        : unit(tried), start(tried), face(tried.face), left(tried.left), points(tried.points), moved(tried.moved), men(tried.men) {
        const bool isSquad = !unit.men.empty();
        unit.x = at.x;
        unit.z = at.z;
        unit.moved = true; // some weapons need the time or a halt
        if (!kindOf(unit).air) spendMetres(unit, cost);
        unit.face = math::atan2(at.x - start.x, start.z - at.z);
        if (isSquad) placeSquad(*now.battle.map, unit, at, guardFace(now.battle, unit, at, &now.known), unit.shape);
    }
    ~Tryout() {
        unit.x = start.x;
        unit.z = start.z;
        unit.face = face;
        unit.left = left;
        unit.points = points;
        unit.moved = moved;
        unit.men = men;
    }
    Tryout(const Tryout&) = delete;
    Tryout& operator=(const Tryout&) = delete;

private:
    Unit& unit;
    Point start;
    double face, left, points;
    bool moved;
    std::vector<Soldier> men;
};

/** Best place within reach. Nothing if nowhere is clearly better than where the unit stands. */
std::optional<Point> pickSpot(const Situation& now, Unit& unit, const Reach& reach) {
    const Wish wish = wishFor(now, unit);
    const bool isStill = isGun(kindOf(unit));
    double bestValue = rateSpot(now, unit, wish, !isStill || !unit.moved) + .1;
    std::optional<Point> best;
    for (const Point at : candidates(now, unit)) {
        const double cost = reach.cost[cellAt(at)];
        if (cost > unit.left || crowded(now.battle, unit, at)) continue;
        const Tryout tryout(now, unit, at, cost);
        const double value = rateSpot(now, unit, wish, !isStill);
        if (value <= bestValue) continue;
        bestValue = value;
        best = at;
    }
    return best;
}

// ── Giving orders ──

/** Drones scout and strike first, then the howitzer, vehicles and squads, so each acts on what the last one found. */
int rankInGroup(const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    return kind.air || kind.drones ? 0 : isGun(kind) ? 1 : kind.inf ? 3 : 2;
}

/** What a drone's strike must be worth. Early on it waits for a good target; Lancets wait for a tank or a howitzer. */
double strikeBar(const Battle& battle, const Unit& unit, bool isLastCall) {
    if (!kindOf(unit).air) return 0;
    if (battle.turn < 5 && unit.kind == KindId::Lancet) return 4;
    if (isLastCall) return .5;
    return battle.turn < 5 ? 1.2 : WORTH_FIRING;
}

std::optional<Outcome> moveToBetterSpot(const Situation& now, Unit& unit) {
    if (whyNoDriving(unit) != Refusal::Allowed) return std::nullopt;
    const std::optional<Point> spot = pickSpot(now, unit, flood(now.battle, unit, unit.left));
    return spot ? doMove(now.battle, unit, *spot) : std::nullopt;
}

std::optional<Outcome> fire(const Situation& now, Unit& unit, const Shot& shot) { return doFire(now.battle, unit, shot.weapon, shot.target); }

/** Board an empty vehicle close by that has yet to move this round. */
std::optional<Outcome> catchLift(Battle& battle, Unit& unit) {
    if (unit.men.empty() || unit.drones || unit.moved || gap(unit, battle.goal) < RIDE_BEYOND) return std::nullopt;
    const auto lift = std::ranges::find_if(battle.units, [&](const Unit& other) {
        return other.side == unit.side && kindOf(other).seats && gap(other, unit) < 90 && whyNoBoarding(battle, unit, other) == Refusal::Allowed
            && (other.acted != battle.turn || (isActive(battle, other) && !other.moved));
    });
    return lift == battle.units.end() ? std::nullopt : doBoard(battle, unit, *lift);
}

/** Let the squad out near the goal or before the vehicle is shot at. */
std::optional<Outcome> dropOff(const Situation& now, Unit& unit) {
    Battle& battle = now.battle;
    if (unit.riders.empty() || (gap(unit, battle.goal) > DROP_WITHIN && !isWatched(now, unit, DANGER_WITHIN))) return std::nullopt;
    const double threat = guardFace(battle, unit, unit);
    for (const double turn : {math::HALF_TURN, 2.4, -2.4, 1.6, -1.6, .8, -.8, 0.0}) { // the far side of the vehicle first
        const Point at = {unit.x + math::sin(threat + turn) * 16, unit.z - math::cos(threat + turn) * 16};
        if (whyNoUnloading(battle, unit, at) == Refusal::Allowed) return doUnload(battle, unit, at);
    }
    return std::nullopt;
}

/** Somebody who can be spared takes over the gun, or else the wheel, from a man who can no longer do it. */
std::optional<Outcome> changeSeats(Battle& battle, Unit& unit) {
    if (unit.seats.size() < 3) return std::nullopt;
    const std::span<const std::string_view> jobs = kindOf(unit).jobs;
    const auto jobOf = [&](std::string_view name) { return static_cast<std::size_t>(std::ranges::find(jobs, name) - jobs.begin()); };
    for (const auto& [station, job] : {std::pair{Station::Gun, jobOf("Gunner")}, std::pair{Station::Drive, jobOf("Driver")}}) {
        if (troubleAt(unit, station) < HOPELESS) continue;
        for (std::size_t spare = 0; spare < jobs.size(); spare++) {
            const bool isSpare = jobs[spare] != "Gunner" && jobs[spare] != "Driver" && unit.wounds[unit.seats[spare]] <= Wound::Light;
            if (!isSpare) continue;
            if (auto outcome = doSwap(battle, unit, spare, job)) return outcome;
        }
    }
    return std::nullopt;
}

/** The weapon to cover a sector with, against the nearest enemy if one is known. */
const Weapon* sectorWeapon(const Battle& battle, const Unit& unit, const Unit* foe) {
    const Weapon* best = nullptr;
    double most = 0;
    for (const Weapon& weapon : kindOf(unit).weapons) {
        if (weapon.slot != WeaponSlot::Main || whyNoSector(unit, weapon, false) != Refusal::Allowed) continue;
        const double rounds = weapon.perMan > 0 ? alive(unit) * weapon.perMan : weapon.shots;
        double value = weapon.dart ? .5 : rounds;
        if (foe && foe->men.empty()) value = hullHit(battle, unit, weapon, *foe, plateOf(unit, *foe, weapon)) * rounds;
        if (value > most) {
            best = &weapon;
            most = value;
        }
    }
    return best;
}

/** A machine gunner with nobody to hit keeps the nearest enemy's head down. */
std::optional<Outcome> keepHeadsDown(const Situation& now, Unit& unit) {
    if (!isSoldier(unit) || !unit.main) return std::nullopt;
    const Weapon* weapon = weaponOf(kindOf(unit), WeaponId::Pk);
    if (!weapon) return std::nullopt;
    for (const Unit* foe : now.foes) {
        if (!isSoldier(*foe) || isPinned(*foe)) continue;
        if (auto outcome = doSuppress(now.battle, unit, *weapon, *foe)) return outcome;
    }
    return std::nullopt;
}

/** Soldiers get low once they are where they want to be, and lie down under fire. */
std::optional<Outcome> getLow(const Situation& now, Unit& unit) {
    if (!isSoldier(unit)) return std::nullopt;
    const Posture low = unit.pressure > 55 ? Posture::Prone : Posture::Crouch;
    return unit.posture >= low ? std::nullopt : doPose(now.battle, unit, low);
}

/** Up again to walk, unless too much is flying about. */
std::optional<Outcome> getUp(const Situation& now, Unit& unit) {
    if (!isSoldier(unit) || unit.moved || unit.posture == Posture::Stand || unit.pressure > 45) return std::nullopt;
    return gap(unit, destination(now.battle, unit)) > 40 ? doPose(now.battle, unit, Posture::Stand) : std::nullopt;
}

/** Whoever has not fired covers the ground that the enemy will come over. */
std::optional<Outcome> coverSector(const Situation& now, Unit& unit) {
    if (now.battle.rules != RuleSet::Pc || !unit.main || unit.sector) return std::nullopt;
    const std::vector<const Unit*> grounded = onTheGround(now.foes);
    const auto nearest = std::ranges::min_element(grounded, {}, [&](const Unit* foe) { return gap(*foe, unit); });
    const Unit* foe = nearest == grounded.end() ? nullptr : *nearest;
    const Weapon* weapon = sectorWeapon(now.battle, unit, foe);
    if (!weapon) return std::nullopt;
    const Point ahead = facing(0, 100, guardFace(now.battle, unit, unit, &now.known));
    return doSector(now.battle, unit, *weapon, foe ? Point(*foe) : Point{std::clamp(unit.x + ahead.x, 1.0, MW - 1), std::clamp(unit.z + ahead.z, 1.0, MH - 1)}, false);
}

/** First pass: launch a drone, or move, then main weapon, then bonus weapon. */
std::optional<Outcome> act(const Situation& now, Unit& unit) {
    if (auto outcome = changeSeats(now.battle, unit)) return outcome;
    if (auto outcome = getUp(now, unit)) return outcome;
    if (auto outcome = doLaunch(now.battle, unit)) return outcome;
    if (auto outcome = catchLift(now.battle, unit)) return outcome;
    if (auto outcome = dropOff(now, unit)) return outcome;
    const UnitKind& kind = kindOf(unit);
    const std::optional<Shot> shot = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt;
    const bool isReady = shot && shot->value > strikeBar(now.battle, unit, false);
    if (!unit.moved && unit.left > 20 && !isGun(kind) && !(kind.air && isReady)) {
        if (auto outcome = moveToBetterSpot(now, unit)) return outcome;
    }
    if (isReady) {
        if (auto outcome = fire(now, unit, *shot)) return outcome;
    }
    const std::optional<Shot> extra = unit.bonus ? bestShot(now, unit, WeaponSlot::Bonus) : std::nullopt;
    if (!extra) return std::nullopt;
    const std::optional<Shot> screen = smokePlan(now, unit);
    return screen && screen->value > extra->value ? std::nullopt : fire(now, unit, *extra); // keep the bonus action for smoke
}

/** Second pass, once everyone has moved and seen what there is to see: late shots and smoke. */
std::optional<Outcome> finish(const Situation& now, Unit& unit) {
    if (auto outcome = dropOff(now, unit)) return outcome;
    const std::optional<Shot> shot = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt;
    if (shot && shot->value > strikeBar(now.battle, unit, true)) {
        if (auto outcome = fire(now, unit, *shot)) return outcome;
    }
    const std::optional<Shot> screen = smokePlan(now, unit);
    if (screen) return fire(now, unit, *screen);
    if (auto outcome = keepHeadsDown(now, unit)) return outcome;
    if (auto outcome = getLow(now, unit)) return outcome; // first, since watching a sector takes all the time a soldier has left
    return coverSector(now, unit);
}

/** Last of all, a howitzer that was found gets away. */
std::optional<Outcome> escape(const Situation& now, Unit& unit) {
    const bool isFound = isGun(kindOf(unit)) && !unit.moved && isWatched(now, unit, 600);
    return isFound ? moveToBetterSpot(now, unit) : std::nullopt;
}

} // namespace

Commander::Stage Commander::stageOf(const Battle& battle, const Unit& unit) const {
    const auto note = progress.find(unit.id);
    return note != progress.end() && note->second.turn == battle.turn ? note->second.stage : Stage::Fresh;
}

std::optional<Outcome> Commander::step(Battle& battle) {
    if (battle.over) return std::nullopt;
    const Known known = knownEnemies(battle, battle.side);
    std::vector<const Unit*> foes;
    for (const Unit& unit : battle.units) {
        if (known.contains(unit.id)) foes.push_back(&unit);
    }
    std::vector<Unit*> group = active(battle);
    if (whose == Whose::Allies) std::erase_if(group, [](const Unit* unit) { return !unit->isAllied; });
    std::ranges::stable_sort(group, {}, [](const Unit* unit) { return rankInGroup(*unit); });

    const Situation now{battle, foes, known};
    for (Unit* unit : group) {
        if (stageOf(battle, *unit) != Stage::Fresh) continue;
        if (auto outcome = act(now, *unit)) return outcome;
        progress[unit->id] = {battle.turn, Stage::Acted};
    }
    for (Unit* unit : group) {
        if (stageOf(battle, *unit) != Stage::Acted) continue;
        if (auto outcome = finish(now, *unit)) return outcome;
        progress[unit->id] = {battle.turn, Stage::Finished};
        if (auto outcome = escape(now, *unit)) return outcome;
    }
    return std::nullopt;
}

} // namespace kombat
