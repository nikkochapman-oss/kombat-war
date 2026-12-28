#include "Commanding.h"

namespace kombat {
namespace {

constexpr double HOPELESS = .75;   // trouble at the gun or the wheel that is worth a turn to end
constexpr int REMEMBERS_FOR = 3;   // rounds
constexpr double DRAWN_BACK = 60;  // metres further from the goal than before: he is leaving
constexpr double CLOSE_LOOK = 60, BODY_SEEN_FROM = 240; // metres from which it is certain that nobody is there any more, or that he has fallen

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
    std::optional<Point> spot = pickSpot(now, unit, flood(now.battle, unit, unit.left));
    if (!spot) spot = wayRound(now, unit, wishFor(now, unit));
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
    const Weapon* weapon = isSoldier(unit) ? weaponOf(kindOf(unit), WeaponId::Pk) : nullptr;
    const std::optional<Point> target = weapon ? targetToSuppress(now, unit, *weapon) : std::nullopt;
    return target ? doSuppress(now.battle, unit, *weapon, *target) : std::nullopt;
}

/** Soldiers get low once they are where they want to be, and lie down under fire or to stay unseen. */
std::optional<Outcome> getLow(const Situation& now, Unit& unit, const Wish& wish) {
    if (!isSoldier(unit)) return std::nullopt;
    const Posture low = unit.pressure > 55 || wish.isQuiet ? Posture::Prone : Posture::Crouch;
    return unit.posture >= low ? std::nullopt : doPose(now.battle, unit, low);
}

/** Up again to walk, unless too much is flying about. Whoever must not be seen goes bent low. */
std::optional<Outcome> getUp(const Situation& now, Unit& unit, const Wish& wish) {
    const Posture upright = wish.stealth > 0 ? Posture::Crouch : Posture::Stand;
    if (!isSoldier(unit) || unit.moved || wish.stays || unit.posture == upright || unit.pressure > 45) return std::nullopt;
    const bool wantsToGo = gap(unit, wish.goal) > std::max(FAR_OFF, wish.standOff) && (pickSpot(now, unit, flood(now.battle, unit, unit.left)) || wayRound(now, unit, wish));
    return wantsToGo ? doPose(now.battle, unit, upright) : std::nullopt;
}

/** Snap shots would give away whoever has to stay unseen. Guards who expect nobody are not ready for any until somebody is seen. */
std::optional<Outcome> keepQuiet(const Situation& now, Unit& unit, const Wish& wish) {
    const bool holdsFire = wish.isQuiet || (unit.holdsFire && now.firstContact == 0);
    return isSoldier(unit) && unit.holdsFire != holdsFire ? doHoldFire(now.battle, unit, holdsFire) : std::nullopt;
}

/** Smoke in front of those who are about to run. */
std::optional<Outcome> screenTheRush(const Situation& now, Unit& unit, const Wish& wish) {
    if (!wish.screens || unit.moved || !isSoldier(unit)) return std::nullopt;
    const std::optional<Shot> screen = smokePlan(now, unit);
    return screen ? fire(now, unit, *screen) : std::nullopt;
}

/** A grenade first when the enemy is close enough for one. */
std::optional<Outcome> throwGrenade(const Situation& now, Unit& unit, const Wish& wish) {
    if (!isSoldier(unit) || wish.isQuiet) return std::nullopt;
    const std::optional<Shot> grenade = bestShot(now, unit, WeaponSlot::Bonus);
    return grenade ? fire(now, unit, *grenade) : std::nullopt;
}

/** Whoever has not fired covers the ground that the enemy will come over. */
std::optional<Outcome> coverSector(const Situation& now, Unit& unit, const Wish& wish) {
    if (now.battle.rules != RuleSet::Pc || !unit.main || unit.sector || unit.holdsFire) return std::nullopt;
    const std::vector<const Unit*> grounded = onTheGround(now.foes);
    const auto nearest = std::ranges::min_element(grounded, {}, [&](const Unit* foe) { return gap(*foe, unit); });
    const Unit* foe = nearest == grounded.end() ? nullptr : *nearest;
    const Weapon* weapon = sectorWeapon(now.battle, unit, foe);
    if (!weapon) return std::nullopt;
    const Point ahead = facing(0, 100, guardFace(now.battle, unit, unit, &now.known));
    const Point front = wish.sharesGround ? groundToWatch(now, unit) : Point{std::clamp(unit.x + ahead.x, 1.0, MW - 1), std::clamp(unit.z + ahead.z, 1.0, MH - 1)};
    return doSector(now.battle, unit, *weapon, foe ? Point(*foe) : front, false);
}

/** Notes where the enemies in sight are, and forgets the others when their place turns out empty or when too much time has gone by. */
void remember(const Battle& battle, const std::vector<const Unit*>& foes, const Known& known, Memory& memory) {
    const auto isViewed = [&](Point place, double within) {
        return std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.side == battle.side && gap(unit, place) < within && clear(battle, unit, eyeOf(unit), place, 1); });
    };
    std::erase_if(memory, [&](const auto& entry) {
        const auto& [id, sighting] = entry;
        if (known.contains(id)) return false;
        const bool isDown = !findUnit(battle, id);
        return battle.turn - sighting.turn > REMEMBERS_FOR || isViewed(sighting, isDown ? BODY_SEEN_FROM : CLOSE_LOOK);
    });
    for (const Unit* foe : foes) {
        if (kindOf(*foe).air) continue;
        Sighting& sighting = memory[foe->id];
        static_cast<Point&>(sighting) = *foe;
        sighting.turn = battle.turn;
        sighting.nearest = std::min(sighting.nearest, gap(*foe, battle.goal));
        if (!foe->loud || sighting.lastShot == battle.turn) continue;
        sighting.shots++;
        sighting.lastShot = battle.turn;
    }
}

/** First pass: launch a drone, or move, then main weapon, then bonus weapon. */
std::optional<Outcome> act(const Situation& now, Unit& unit) {
    if (isOfDroneTeam(now.battle, unit)) return flyAsTold(now, unit);
    const Wish wish = wishFor(now, unit);
    if (auto outcome = changeSeats(now.battle, unit)) return outcome;
    if (auto outcome = keepQuiet(now, unit, wish)) return outcome;
    if (wish.suppresses) {
        if (auto outcome = keepHeadsDown(now, unit)) return outcome;
    }
    if (auto outcome = throwGrenade(now, unit, wish)) return outcome;
    if (auto outcome = screenTheRush(now, unit, wish)) return outcome;
    if (auto outcome = getUp(now, unit, wish)) return outcome;
    if (wish.launches) {
        if (auto outcome = doLaunch(now.battle, unit)) return outcome;
    }
    if (auto outcome = catchLift(now.battle, unit)) return outcome;
    if (auto outcome = dropOff(now, unit)) return outcome;
    const UnitKind& kind = kindOf(unit);
    const std::optional<Shot> shot = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt;
    const bool isReady = shot && shot->value > strikeBar(now.battle, unit, false);
    if (!unit.moved && !wish.stays && unit.left > 20 && !isGun(kind) && !(kind.air && isReady)) {
        if (auto outcome = moveToBetterSpot(now, unit)) return outcome;
    }
    if (wish.isQuiet) return std::nullopt;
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
    if (isOfDroneTeam(now.battle, unit)) return flyAsTold(now, unit);
    const Wish wish = wishFor(now, unit);
    if (wish.isQuiet) return getLow(now, unit, wish);
    if (auto outcome = dropOff(now, unit)) return outcome;
    const std::optional<Shot> shot = unit.main ? bestShot(now, unit, WeaponSlot::Main) : std::nullopt;
    if (shot && shot->value > strikeBar(now.battle, unit, true)) {
        if (auto outcome = fire(now, unit, *shot)) return outcome;
    }
    const bool isLyingInWait = wish.sharesGround && wish.opensWithin > 0; // smoke would give him away, and take his own view
    const std::optional<Shot> screen = isLyingInWait ? std::nullopt : smokePlan(now, unit);
    if (screen) return fire(now, unit, *screen);
    if (auto outcome = keepHeadsDown(now, unit)) return outcome;
    if (auto outcome = getLow(now, unit, wish)) return outcome; // first, since watching a sector takes all the time a soldier has left
    return coverSector(now, unit, wish);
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

    Mind& mind = minds[static_cast<std::size_t>(battle.side)];
    remember(battle, foes, known, mind.memory);
    if (mind.firstContact == 0 && !onTheGround(foes).empty()) mind.firstContact = battle.turn;
    const bool isEnemyLeaving = !mind.memory.empty() && std::ranges::all_of(mind.memory, [&](const auto& entry) { return gap(entry.second, battle.goal) > entry.second.nearest + DRAWN_BACK; });
    const Situation now{battle, foes, known, mind.memory, mind.wishes, mind.firstContact, isEnemyLeaving};
    planBands(now, battle.side, mind.logs, mind.wishes);
    std::ranges::stable_sort(group, {}, [&](const Unit* unit) {
        const auto wish = mind.wishes.find(unit->id);
        return std::pair(wish == mind.wishes.end() ? 0 : wish->second.order, rankInGroup(*unit));
    });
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
