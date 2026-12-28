#include <functional>
#include <map>

#include "Rules.h"

namespace kombat {
namespace {

constexpr double SECTOR_HALF = .4, FINAL_HALF = .07;  // radians to either side: 46 degrees across, and 8 for a final protective line
constexpr double FINAL_REACH = 300;                   // metres, as far as the bullets stay below the height of a man
constexpr double SNAP_HALF = 1.2;                     // how far to either side of its front a unit notices somebody crossing
constexpr double SNAP_SHARE = .6, SNAP_REACH = 250;   // a snap shot goes no further than this share of the range, nor than these metres
constexpr double DAZED = 20;                          // metres later that a vehicle without its commander reacts
constexpr double WORTH_A_ROUND = .5;                  // hull damage below which nobody bothers
constexpr double WASHOUT_REACH = 100;                 // metres to which somebody who is no good far out can cover a sector
constexpr double JUMPY_AIM = .6;
constexpr double OVERLOOKED = 15;                     // metres within which somebody who looks into the distance notices nobody

bool isMachineGun(const Weapon& weapon) {
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    return bullet && bullet != SmallArm::Rifle;
}
/** One big round at a time, which somebody has to load. */
bool isBigGun(const Weapon& weapon) { return weapon.slot == WeaponSlot::Main && weapon.shots == 1 && !weapon.suicide && !smallArmOf(weapon); }
/** Fired straight at what the gunner sees. */
bool isDirect(const Weapon& weapon) { return weapon.need == Need::Los && !weapon.arc && !weapon.suicide && !weapon.clouds && !weapon.airOnly; }

/** Can this weapon be fired now, whoever's turn it is? */
bool isLoaded(const Unit& unit, const Weapon& weapon) {
    if ((weapon.ammo && !unit.ammo[weapon.id]) || !hasRounds(unit, weapon)) return false;
    if (isBigGun(weapon) && unit.reloading) return false;
    if (needsGun(weapon) && unit.faults[Fault::Gun]) return false;
    return unit.seats.empty() || isManned(unit, stationOf(unit, weapon));
}

/** What a weapon would do to a target: hull damage or soldiers. Only for comparing the weapons of one unit. */
double effectOf(const Battle& battle, const Unit& unit, const Weapon& weapon, const Unit& target) {
    const double rounds = weapon.perMan > 0 ? alive(unit) * weapon.perMan : weapon.shots;
    if (target.men.empty()) {
        const double damage = hullHit(battle, unit, weapon, target, plateOf(unit, target, weapon)) * rounds;
        return damage > WORTH_A_ROUND ? damage : 0;
    }
    return weapon.dart ? 0 : weapon.acc * rounds; // a burst, for men on the move
}

bool endangersFriends(const Battle& battle, const Unit& unit, const Weapon& weapon, const Unit& target) {
    return weapon.blast && std::ranges::any_of(battle.units, [&](const Unit& other) { return other.side == unit.side && other.id != target.id && !other.hasGivenUp && !kindOf(other).air && gap(other, target) < weapon.blast->severe + kindOf(other).size; });
}

/** The weapon that a gunner grabs. Missiles and rockets take too long. */
const Weapon* snapWeapon(const Battle& battle, const Unit& unit, const Unit& target) {
    const Weapon* best = nullptr;
    double most = 0;
    for (const Weapon* carried : weaponsOf(unit)) {
        const Weapon& weapon = *carried;
        const bool isQuick = isDirect(weapon) && weapon.setup == 0 && !weapon.still && (weapon.ammo == 0 || weapon.shots > 1);
        const bool isWaste = !target.men.empty() && isBigGun(weapon);
        const double share = isAtMercyOf(unit, SoldierTrait::Jumpy) ? 1 : SNAP_SHARE;
        if (!isQuick || isWaste || !isLoaded(unit, weapon) || gap(unit, target) > std::min(SNAP_REACH, weapon.range * share)) continue;
        if (const double effect = effectOf(battle, unit, weapon, target); effect > most) {
            best = &weapon;
            most = effect;
        }
    }
    return best;
}

/** Some fire all the same when somebody turns up. */
bool isHoldingFire(const Unit& unit) { return unit.holdsFire && !isOffTheLeash(unit) && !isAtMercyOf(unit, SoldierTrait::Jumpy); }

/** Drone pilots and missile teams stay hidden; for the latter there is the sector of fire. */
bool mightSnap(const Battle& battle, const Unit& unit) {
    const UnitKind& kind = kindOf(unit);
    return unit.snap && isFighting(unit) && !isHoldingFire(unit) && !kind.air && !kind.team && !isFlying(battle, unit);
}

/** Who is pinned, or has a friend on his shoulders or a prisoner to watch, does not react. */
bool isAlert(const Unit& unit) { return !isPinned(unit) && !isFrozen(unit) && !unit.carrying && unit.prisoners.empty(); }

bool isAcrossFront(const Unit& unit, Point at) {
    const double half = SNAP_HALF * traitFactor(unit, &Effects::view);
    return isInArc(unit.face, half, unit, at) || (unit.men.empty() && isInArc(unit.aim, half, unit, at));
}

struct Reaction {
    const Weapon* weapon = nullptr;
    double aim = 0; // factor on the chance to hit
    bool fromSector = false;
};

/** How a unit reacts to an enemy that has moved so many metres in its view, if at all. */
std::optional<Reaction> reactionTo(const Battle& battle, const Unit& unit, const Unit& mover, double inView) {
    if (!isAlert(unit)) return std::nullopt;
    if (unit.sector && unit.sector->shots > 0 && covers(unit, mover)) {
        const Weapon& weapon = *weaponOf(unit, unit.sector->weapon);
        const bool isUseful = isLoaded(unit, weapon) && gap(unit, mover) >= weapon.min && effectOf(battle, unit, weapon, mover) > 0 && !endangersFriends(battle, unit, weapon, mover);
        if (isUseful) return Reaction{&weapon, traitFactor(unit, &Effects::watching), true};
    }
    const Rank& rank = rankAt(unit.skill);
    const bool isJumpy = isAtMercyOf(unit, SoldierTrait::Jumpy);
    const double late = isJumpy ? 0 : rank.late * delayFor(battle, unit) + DAZED * troubleAt(unit, Station::Command);
    const bool isOverlooked = isAtMercyOf(unit, SoldierTrait::EagleEyes) && gap(unit, mover) < OVERLOOKED;
    if (!mightSnap(battle, unit) || !isAcrossFront(unit, mover) || isOverlooked || inView < late) return std::nullopt;
    const Weapon* weapon = snapWeapon(battle, unit, mover);
    if (!weapon || endangersFriends(battle, unit, *weapon, mover)) return std::nullopt;
    return Reaction{weapon, rank.snap * (isJumpy ? JUMPY_AIM : 1), false};
}

void react(Battle& battle, Unit& unit, const Reaction& reaction, const Unit& mover, Action& action) {
    if (reaction.fromSector) unit.sector->shots--;
    else unit.snap = false;
    const bool isAmbush = isAmbushing(battle, unit);
    const Point at = mover;
    fireAtOnce(battle, unit, *reaction.weapon, mover, reaction.aim, reaction.fromSector ? Occasion::Sector : Occasion::AtOnce, action);
    startle(battle, unit.id, at, isAmbush, action);
}

/** Everybody who has reacted to a move so far, and how long the others have had the mover in view. */
class Watchers {
public:
    Watchers(const Battle& battle, const Unit& mover, const std::vector<Point>& path) {
        double length = 0;
        for (std::size_t i = 1; i < path.size(); i++) length += gap(path[i - 1], path[i]);
        for (const Unit& unit : battle.units) {
            const bool isAwake = (unit.sector && unit.sector->shots > 0) || mightSnap(battle, unit);
            const double reach = std::max(SNAP_REACH, unit.sector ? unit.sector->reach : 0);
            if ((unit.side != mover.side || mistakes(unit, mover)) && isAwake && gap(unit, mover) < reach + length) inView[unit.id] = 0;
        }
    }

    /** The mover has gone so many metres further. */
    void fire(Battle& battle, Unit& mover, double step, const std::function<void()>& beforeShot, Action& action) {
        for (auto watcher = inView.begin(); watcher != inView.end() && isOnField(battle, mover);) {
            Unit* unit = findUnit(battle, watcher->first);
            if (!unit) {
                watcher = inView.erase(watcher);
                continue;
            }
            const bool isNear = gap(*unit, mover) < std::max(SNAP_REACH, unit->sector ? unit->sector->reach : 0) + SQUAD_REACH;
            const bool isSeen = isNear && hasLine(battle, *unit, mover) && (mistakes(*unit, mover) ? spotsFrom(battle, *unit, *unit, mover) : seen(battle, unit->side, mover));
            watcher->second = isSeen ? watcher->second + step : 0;
            const std::optional<Reaction> reaction = isSeen ? reactionTo(battle, *unit, mover, watcher->second) : std::nullopt;
            if (!reaction) {
                ++watcher;
                continue;
            }
            beforeShot();
            react(battle, *unit, *reaction, mover, action);
            watcher = inView.erase(watcher); // once for each move
        }
    }
    bool isEmpty() const { return inView.empty(); }

private:
    std::map<int, double> inView; // by unit id
};

} // namespace

bool isInArc(double middle, double half, Point from, Point at) {
    using math::HALF_TURN;
    const double bearing = math::atan2(at.x - from.x, from.z - at.z);
    return std::abs(std::remainder(bearing - middle, 2 * HALF_TURN)) <= half;
}

void spendRound(const Battle& battle, Unit& unit, const Weapon& weapon) {
    if (weapon.ammo) unit.ammo[weapon.id]--;
    if (weapon.magazine) unit.loaded[weapon.id] = std::max(0, unit.loaded[weapon.id] - weapon.spends);
    if (!weapon.quiet) unit.loud = true;
    if (battle.rules == RuleSet::Pc && isBigGun(weapon) && unit.skill < ELITE) unit.reloading = true; // the best crews are done before anyone can use it
}

const Weapon* readyWeapon(const Battle& battle, const Unit& unit, const Unit& target) {
    if (!isAlert(unit) || !mightSnap(battle, unit) || !isFighting(target) || kindOf(target).air || !seen(battle, unit.side, target) || !hasLine(battle, unit, target)) return nullptr;
    const std::vector<const Weapon*> weapons = weaponsOf(unit);
    const auto weapon = std::ranges::find_if(weapons, [&](const Weapon* other) { return smallArmOf(*other) && isLoaded(unit, *other) && gap(unit, target) <= other->range; });
    return weapon == weapons.end() ? nullptr : *weapon;
}

void fireAtOnce(Battle& battle, Unit& unit, const Weapon& weapon, const Unit& target, double aim, Occasion occasion, Action& action) {
    unit.aim = math::atan2(target.x - unit.x, unit.z - target.z);
    spendRound(battle, unit, weapon);
    shoot(battle, unit, weapon, target, aim, occasion, action);
}

std::vector<Point> runGauntlet(Battle& battle, Unit& mover, const std::vector<Point>& path, Action& action) {
    Watchers watchers(battle, mover, path);
    const Posture posture = mover.posture;
    std::vector<Point> travelled = {path[0]}, unshown = {path[0]};
    const auto show = [&] {
        if (unshown.back().x != mover.x || unshown.back().z != mover.z) unshown.push_back(mover);
        if (unshown.size() > 1) action.events.push_back(event::Moved{mover.id, unshown});
        unshown.assign(1, mover);
    };
    for (std::size_t leg = 1; leg < path.size(); leg++) {
        const Point a = path[leg - 1], b = path[leg];
        const double length = gap(a, b);
        const int steps = watchers.isEmpty() ? 1 : std::max(1, static_cast<int>(std::ceil(length / WALK_STEP)));
        if (length > 0) mover.face = math::atan2(b.x - a.x, a.z - b.z);
        for (int step = 1; step <= steps; step++) {
            mover.x = step == steps ? b.x : a.x + (b.x - a.x) * step / steps;
            mover.z = step == steps ? b.z : a.z + (b.z - a.z) * step / steps;
            watchers.fire(battle, mover, length / steps, show, action);
            if (!isOnField(battle, mover) || whyNoDriving(mover) != Refusal::Allowed || mover.posture != posture) {
                travelled.push_back(mover);
                return travelled;
            }
        }
        travelled.push_back(b);
        unshown.push_back(b);
    }
    show();
    return travelled;
}

// ── What a view shows ──

Alert alertOf(const Battle& battle, const Unit& unit) {
    if (unit.sector && unit.sector->shots > 0) return Alert::Covering;
    if (unit.reloading) return Alert::Reloading;
    if (isHoldingFire(unit)) return Alert::HoldingFire;
    return mightSnap(battle, unit) ? Alert::Ready : Alert::Spent;
}

Sector sectorFor(const Unit& unit, const Weapon& weapon, Point at, bool isFinal) {
    int shots = isFinal ? 4 : isBigGun(weapon) && unit.skill < ELITE ? 1 : 2;
    if (usesPoints(unit) && !isBigGun(weapon)) { // the longer he has been watching, the more often he fires
        const double spare = std::max(0.0, unit.points - weapon.points);
        shots = isFinal ? 2 + static_cast<int>(spare / 2) : 1 + static_cast<int>(spare / 3);
    }
    const double limit = has(unit, SoldierTrait::RangeWashout) ? WASHOUT_REACH : isFinal ? FINAL_REACH : weapon.range;
    return {weapon.id, math::atan2(at.x - unit.x, unit.z - at.z), isFinal ? FINAL_HALF : SECTOR_HALF, std::min(limit, weapon.range), shots, isFinal};
}

bool covers(const Unit& unit, Point at) { return unit.sector && gap(unit, at) <= unit.sector->reach && isInArc(unit.sector->face, unit.sector->half, unit, at); }

std::vector<int> whoCovers(const Battle& battle, int side, Point at) {
    std::vector<int> ids;
    for (const Unit& unit : battle.units) {
        if (unit.side == side || !seen(battle, side, unit)) continue;
        const bool isInSector = unit.sector && unit.sector->shots > 0 && covers(unit, at);
        const bool isInFront = mightSnap(battle, unit) && gap(unit, at) < SNAP_REACH && isAcrossFront(unit, at);
        if ((isInSector || isInFront) && hasLine(battle, unit, at)) ids.push_back(unit.id);
    }
    return ids;
}

// ── Orders ──

Refusal whyNoSector(const Unit& unit, const Weapon& weapon, bool isFinal) {
    if (!isDirect(weapon)) return Refusal::CannotCover;
    if (isFinal && !isMachineGun(weapon)) return Refusal::NoMachineGun;
    if (!unit.prisoners.empty()) return Refusal::HandsFull;
    return whyNoWeapon(unit, weapon);
}

std::optional<Outcome> doSector(Battle& battle, Unit& unit, const Weapon& weapon, Point at, bool isFinal) {
    if (battle.over || battle.setup || battle.rules != RuleSet::Pc || !isActive(battle, unit)) return std::nullopt;
    if (!isPoint(at) || gap(unit, at) < 1 || whyNoSector(unit, weapon, isFinal) != Refusal::Allowed) return std::nullopt;
    unit.sector = sectorFor(unit, weapon, at, isFinal);
    if (usesPoints(unit)) pay(unit, unit.points); // watching takes the rest of his turn
    else spendTime(unit, weapon);
    unit.aim = unit.sector->face;
    battle.orders.push_back(order::Sector{unit.id, weapon.id, at, isFinal});
    return Outcome{{event::Covering{unit.id}}};
}

std::optional<Outcome> doHoldFire(Battle& battle, Unit& unit, bool on) {
    if (battle.over || battle.rules != RuleSet::Pc || !canOrder(battle, unit) || unit.holdsFire == on) return std::nullopt;
    unit.holdsFire = on;
    battle.orders.push_back(order::HoldFire{unit.id, on});
    return Outcome{};
}

} // namespace kombat
