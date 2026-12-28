#include "Kombat/Leaving.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr std::size_t COMMANDER = 0, GUNNER = 1, DRIVER = 2; // jobs in a BTR

/** An empty carrier in the open, a driver and a gunner of ours beside it, an ally 60 m ahead of it, usually with a tank, and an enemy far away. */
struct Yard {
    KindId carrier = KindId::Btr, friendly = KindId::T64;
    Point at = openField();
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z + 8}, {0, KindId::UaGunner, at.x, at.z - 8}, {1, carrier, at.x, at.z, 1.5708}, {0, friendly, at.x + 60, at.z + 25, -1.5708}, {1, KindId::RuRifle, 900, 60}});
    Unit &driver = unitAt(battle, 0), &gunner = unitAt(battle, 1), &vehicle = unitAt(battle, 2), &ally = unitAt(battle, 3), &enemy = unitAt(battle, 4);

    Yard() : Yard(KindId::Btr, KindId::T64) {}
    Yard(KindId vehicleKind, KindId allyKind) : carrier(vehicleKind), friendly(allyKind) {
        driver.uid = 1;
        gunner.uid = 2;
        driver.drives = gunner.guns = true;
        ally.isAllied = true;
        for (Unit& unit : battle.units) unit.acted = battle.turn;
        vehicle.acted = 0;
        takeSeats(vehicle, 0);
        vehicle.isParked = true;
        enlist(battle);
    }
    bool getIn(Unit& unit, std::optional<std::size_t> job = {}) { return applyOrder(battle, order::GetIn{unit.id, vehicle.id, job}).has_value(); }
    /** Both of them, and it is theirs to drive with a whole turn. */
    void man() {
        CHECK(getIn(driver, DRIVER) && getIn(gunner, GUNNER));
        refresh(vehicle);
    }
    std::optional<Outcome> drive(double metres) { return applyOrder(battle, order::Move{vehicle.id, {at.x + metres, at.z}, {}}); }
    void destroyIt() {
        Action action;
        destroy(battle, vehicle, action);
    }
};

int shotsBy(const Outcome& outcome, int id) {
    return static_cast<int>(std::ranges::count_if(outcome.events, [&](const Event& event) {
        const event::Shot* shot = std::get_if<event::Shot>(&event);
        return shot && shot->unit == id;
    }));
}

Casualty lying(int id, const Unit& carrier) { return {carrier, id, 9, KindId::UaRifle, "", Severity::Serious, 4, true, false, false, carrier.id}; }

} // namespace

TEST("a parked vehicle belongs to nobody: it sees nothing, is no enemy, and does nothing") {
    Yard yard;
    CHECK(!isFighting(yard.vehicle) && !knownEnemies(yard.battle, 0).contains(yard.vehicle.id) && !seen(yard.battle, 1, yard.driver));
    const Weapon& rocket = weapon(KindId::UaRocket, WeaponId::Nlaw);
    yard.driver.x -= 60;
    CHECK(whyNoShot(yard.battle, yard.driver, rocket, yard.vehicle) == Refusal::Allowed); // but it can be destroyed
    const int kills = yard.driver.kills;
    noteKill(yard.battle, yard.driver, yard.vehicle);
    CHECK(yard.driver.kills == kills);
}

TEST("a plan brings it into the battle, and it counts for neither side") {
    Plan plan;
    plan.goal.limit = 20;
    plan.breaksAt = .5;
    plan.forces[0] = {planned({500, 1200}, KindId::UaRifle), planned({520, 1200}, KindId::UaRifle)};
    plan.forces[0][0].drives = plan.forces[0][1].guns = true;
    plan.forces[1] = {planned({500, 1200}, KindId::RuRifle), planned({520, 1200}, KindId::RuRifle)};
    plan.parked = {planned({300, 900}, KindId::Btr)};
    Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 3, plan);
    Unit& vehicle = *std::ranges::find(battle.units, KindId::Btr, &Unit::kind);
    CHECK(unitAt(battle, 0).drives && !unitAt(battle, 0).guns && unitAt(battle, 1).guns);
    CHECK(vehicle.isParked && vehicle.x == 300 && vehicle.z == 900 && vehicle.crew.empty() && std::ranges::find(battle.order, vehicle.id, &Entry::id) == battle.order.end());
    checkVictory(battle);
    CHECK(!battle.over);
    Action action;
    for (int left = 0; left < 2; left++) destroy(battle, *std::ranges::find(battle.units, KindId::RuRifle, &Unit::kind), action);
    checkVictory(battle);
    CHECK(battle.over && battle.over->winner == 0 && battle.over->why == Ending::Wiped);
}

TEST("somebody beside it gets in and drives off, and is nowhere else meanwhile") {
    Yard yard;
    yard.ally.x = 100;
    const int id = yard.driver.id;
    CHECK(whyNoDriving(yard.vehicle) == Refusal::NobodyDrives);
    CHECK(yard.getIn(yard.driver, DRIVER) && !findUnit(yard.battle, id) && riderAt(yard.vehicle, DRIVER)->id == id);
    CHECK(yard.vehicle.side == 0 && isActive(yard.battle, yard.vehicle) && !yard.vehicle.main && whyNoDriving(yard.vehicle) == Refusal::Allowed);
    CHECK(yard.drive(60) && gap(yard.vehicle, yard.at) > 40 && isNear(findPerson(yard.battle, 1)->x, yard.vehicle.x) && fateOf(yard.battle, 1) == Fate::Unhurt);
}

TEST("nobody gets in from far away, onto somebody's lap, or into a job with his hands full") {
    Yard yard;
    yard.driver.x -= 20;
    CHECK(whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, {}) == Refusal::TooFarAway);
    CHECK(yard.getIn(yard.gunner, GUNNER));
    yard.driver.x += 20;
    CHECK(whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, GUNNER) == Refusal::SeatTaken && whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, 7) == Refusal::NoSuchSeat);
    yard.driver.carrying = 99;
    CHECK(whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, DRIVER) == Refusal::HandsFull && whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, {}) == Refusal::Allowed);
    CHECK(whyNoGettingIn(yard.battle, yard.driver, yard.ally, {}) == Refusal::NotNow);
}

TEST("the enemy does not climb in with them, nor does a pilot whose drone is in the air, and a jammer stays outside") {
    Yard yard;
    yard.gunner.isJamming = true;
    CHECK(yard.getIn(yard.gunner, GUNNER) && !findPerson(yard.battle, 2)->isJamming);
    yard.enemy.x = yard.vehicle.x + 8;
    yard.enemy.z = yard.vehicle.z;
    CHECK(whyNoGettingIn(yard.battle, yard.enemy, yard.vehicle, {}) == Refusal::NotNow);
    addUnit(yard.battle, 0, KindId::Quad, {500, 500}).pilot = yard.driver.id;
    CHECK(whyNoGettingIn(yard.battle, yard.driver, yard.vehicle, {}) == Refusal::AlreadyFlying);
}

TEST("people get out one by one, close by, onto free ground, and a prisoner only with his guard") {
    Yard yard;
    const int driver = yard.driver.id;
    CHECK(whyNoGettingOut(yard.battle, yard.vehicle, driver, yard.at) == Refusal::NobodyAboard);
    CHECK(yard.getIn(yard.driver, DRIVER));
    const Point beside = {yard.at.x, yard.at.z + 8};
    CHECK(whyNoGettingOut(yard.battle, yard.vehicle, driver, beside) == Refusal::Allowed);
    CHECK(whyNoGettingOut(yard.battle, yard.vehicle, driver, {yard.at.x, yard.at.z + 60}) == Refusal::TooFarFromVehicle);
    CHECK(whyNoGettingOut(yard.battle, yard.vehicle, driver, yard.gunner) == Refusal::NoRoom);
    Unit& prisoner = yard.enemy;
    prisoner.hasGivenUp = true;
    transfer(yard.battle.units, prisoner, yard.vehicle.riders);
    CHECK(whyNoGettingOut(yard.battle, yard.vehicle, prisoner.id, beside) == Refusal::NobodyAboard);
}

TEST("whoever is the last to get out leaves no sector behind") {
    Yard yard;
    yard.ally.x = 100;
    CHECK(yard.getIn(yard.gunner, GUNNER));
    refresh(yard.vehicle);
    CHECK(applyOrder(yard.battle, order::Sector{yard.vehicle.id, WeaponId::Ap, {yard.at.x + 200, yard.at.z}, false}) && yard.vehicle.sector);
    CHECK(applyOrder(yard.battle, order::GetOut{yard.vehicle.id, findPerson(yard.battle, 2)->id, {yard.at.x, yard.at.z - 8}}) && !yard.vehicle.sector);
}

TEST("there is only so much room in it, and a casualty takes a place of his own") {
    const Point at = openField();
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z + 8}, {0, KindId::UaRifle, at.x, at.z - 8}, {1, KindId::T90, at.x, at.z}, {1, KindId::RuRifle, 900, 60}}); // three seats, and no room behind them
    Unit &first = unitAt(battle, 0), &second = unitAt(battle, 1), &tank = unitAt(battle, 2);
    takeSeats(tank, 0);
    tank.isParked = true;
    battle.casualties = {lying(50, first), lying(51, second)};
    first.carrying = 50;
    second.carrying = 51;
    CHECK(applyOrder(battle, order::GetIn{first.id, tank.id, {}}) && whyNoGettingIn(battle, second, tank, {}) == Refusal::NotEnoughSeats);
    second.carrying = 0;
    CHECK(whyNoGettingIn(battle, second, tank, {}) == Refusal::Allowed);
}

TEST("whoever has not learned it drives and fires badly") {
    Yard yard, wrong;
    yard.man();
    CHECK(wrong.getIn(wrong.driver, GUNNER) && wrong.getIn(wrong.gunner, DRIVER));
    const Point to = {yard.at.x + 100, yard.at.z};
    CHECK(strayOf(yard.vehicle, to) == 0 && strayOf(wrong.vehicle, to) > 20);
    const Weapon& gun = kindOf(KindId::Btr).weapons[0];
    CHECK(steadinessOf(yard.vehicle, gun) == 1 && steadinessOf(wrong.vehicle, gun) < .7);
    Yard lookout;
    CHECK(lookout.getIn(lookout.driver, COMMANDER) && troubleAt(lookout.vehicle, Station::Command) == 0); // anybody can keep his eyes open
}

TEST("it is as good as whoever sits at its gun") {
    Yard yard;
    yard.driver.skill = CONSCRIPT;
    yard.gunner.skill = VETERAN;
    CHECK(yard.getIn(yard.driver, DRIVER) && yard.vehicle.skill == CONSCRIPT && yard.getIn(yard.gunner, GUNNER) && yard.vehicle.skill == VETERAN);
}

TEST("two inside can change places") {
    Yard yard;
    yard.man();
    CHECK(applyOrder(yard.battle, order::Swap{yard.vehicle.id, GUNNER, DRIVER}));
    CHECK(riderAt(yard.vehicle, GUNNER)->uid == 1 && strayOf(yard.vehicle, {yard.at.x + 100, yard.at.z}) > 20);
}

TEST("getting in and out again gives the vehicle no second turn") {
    Yard yard;
    yard.ally.x = 100;
    CHECK(yard.getIn(yard.driver, DRIVER) && yard.drive(40));
    const double left = yard.vehicle.left;
    const Point beside = {yard.vehicle.x, yard.vehicle.z + 10};
    const int id = findPerson(yard.battle, 1)->id;
    CHECK(applyOrder(yard.battle, order::GetOut{yard.vehicle.id, id, beside}));
    Unit& driver = *findUnit(yard.battle, id);
    CHECK(yard.vehicle.isParked && driver.points == 0 && !driver.seat);
    driver.points = 8;
    CHECK(left > 0 && yard.getIn(driver, DRIVER) && yard.vehicle.left == 0);
}

TEST("nobody drives and fires in the same turn by climbing out and in again") {
    for (const bool hasDriven : {true, false}) {
        Yard yard;
        yard.ally.x = 100;
        CHECK(yard.getIn(yard.driver, DRIVER));
        yard.battle.turn++; // a round later
        yard.vehicle.acted = yard.battle.turn;
        refresh(yard.vehicle);
        if (hasDriven) CHECK(yard.drive(40));
        const int id = findPerson(yard.battle, 1)->id;
        CHECK(applyOrder(yard.battle, order::GetOut{yard.vehicle.id, id, {yard.vehicle.x, yard.vehicle.z + 10}}));
        CHECK((findUnit(yard.battle, id)->points == 0) == hasDriven);
        CHECK(yard.getIn(*findUnit(yard.battle, id), GUNNER) != hasDriven);
    }
}

TEST("a casualty and a prisoner ride along, and come out again") {
    Yard yard;
    yard.ally.x = 100;
    yard.battle.casualties.push_back(lying(50, yard.driver));
    yard.driver.carrying = 50;
    Action action;
    yard.enemy.x = yard.gunner.x + 4;
    yard.enemy.z = yard.gunner.z;
    const int prisoner = yard.enemy.id, guard = yard.gunner.id;
    addUnit(yard.battle, 1, KindId::RuRifle, {900, 60});
    giveUp(yard.battle, yard.enemy, action);
    CHECK(applyOrder(yard.battle, order::Capture{guard, prisoner}));
    CHECK(whyNoGettingIn(yard.battle, yard.gunner, yard.vehicle, GUNNER) == Refusal::HandsFull);
    const std::size_t room = roomIn(yard.battle, yard.vehicle);
    CHECK(yard.getIn(yard.driver) && yard.getIn(yard.gunner) && roomIn(yard.battle, yard.vehicle) == room - 4);
    CHECK(prisonersOf(yard.battle).size() == 1 && !findUnit(yard.battle, prisoner));
    yard.vehicle.x += 100;
    carryRiders(yard.battle, yard.vehicle, action);
    CHECK(yard.battle.casualties[0].x == yard.vehicle.x);
    CHECK(applyOrder(yard.battle, order::GetOut{yard.vehicle.id, guard, {yard.vehicle.x, yard.vehicle.z + 10}}));
    CHECK(findUnit(yard.battle, prisoner) && guardOf(yard.battle, *findUnit(yard.battle, prisoner))->id == guard && gap(*findUnit(yard.battle, prisoner), *findUnit(yard.battle, guard)) < 5);
    Unit& medic = addUnit(yard.battle, 0, KindId::UaMedic, {yard.vehicle.x, yard.vehicle.z - 7});
    CHECK(whyNoLift(yard.battle, medic, yard.battle.casualties[0]) == Refusal::Allowed);
}

TEST("a casualty who has been carried may still ride, but after that nobody takes him further in this turn") {
    Yard yard;
    yard.ally.x = 100;
    yard.battle.casualties.push_back({yard.gunner, 50, 9, KindId::UaRifle, "", Severity::Serious, 4, true, false, false, 0});
    const Point at = yard.at;
    CHECK(applyOrder(yard.battle, order::Lift{yard.gunner.id, 50}) && applyOrder(yard.battle, order::Move{yard.gunner.id, {at.x - 5, at.z - 8}, {}}));
    refresh(yard.gunner);
    Unit& third = addUnit(yard.battle, 0, KindId::UaRifle, {yard.gunner.x, yard.gunner.z - 5});
    joinGroup(yard.battle, third, yard.gunner, Reason::Dismounted);
    refresh(third);
    CHECK(applyOrder(yard.battle, order::SetDown{yard.gunner.id}) && applyOrder(yard.battle, order::Lift{third.id, 50}));
    CHECK(whyNoDriving(third) == Refusal::HasToWait && applyOrder(yard.battle, order::SetDown{third.id}) && whyNoDriving(third) == Refusal::Allowed);
    CHECK(applyOrder(yard.battle, order::Lift{yard.gunner.id, 50}) && yard.getIn(yard.gunner) && yard.getIn(yard.driver, DRIVER));
    refresh(yard.vehicle);
    waitForCompany(yard.battle, yard.vehicle);
    CHECK(yard.drive(60));
    static_cast<Point&>(third) = {yard.vehicle.x, yard.vehicle.z - 7};
    refresh(third);
    CHECK(applyOrder(yard.battle, order::Lift{third.id, 50}) && third.left == 0 && !applyOrder(yard.battle, order::Move{third.id, {third.x, third.z - 10}, {}}));
    Unit& other = addUnit(yard.battle, 1, KindId::Btr, {third.x, third.z - 8});
    other.isParked = true;
    CHECK(applyOrder(yard.battle, order::GetIn{third.id, other.id, {}}) && whyNoDriving(other) != Refusal::Allowed && other.waits);
}

TEST("a guard who gets out after a ride does not walk on with his prisoner in the same turn, but alone he may") {
    Yard yard;
    yard.ally.x = 100;
    static_cast<Point&>(yard.enemy) = {yard.gunner.x + 4, yard.gunner.z};
    addUnit(yard.battle, 1, KindId::RuRifle, {900, 60});
    const int guard = yard.gunner.id;
    Action action;
    giveUp(yard.battle, yard.enemy, action);
    CHECK(applyOrder(yard.battle, order::Capture{guard, yard.enemy.id}) && yard.getIn(yard.gunner) && yard.getIn(yard.driver, DRIVER));
    refresh(yard.vehicle);
    CHECK(yard.drive(60));
    for (Unit& rider : yard.vehicle.riders) rider.acted = 0; // both got in the round before
    CHECK(applyOrder(yard.battle, order::GetOut{yard.vehicle.id, guard, {yard.vehicle.x, yard.vehicle.z + 10}}));
    const Unit& out = *findUnit(std::as_const(yard.battle), guard);
    CHECK(out.waits && out.left == 0 && out.points > 0);
    CHECK(applyOrder(yard.battle, order::LeaveBe{guard}) && out.left > 0);
}

TEST("shots and kills from a taken vehicle are its gunner's, and those of the machine gun on the roof its commander's") {
    Yard yard;
    yard.ally.x = 100;
    yard.man();
    static_cast<Point&>(yard.enemy) = {yard.at.x + 60, yard.at.z};
    addUnit(yard.battle, 1, KindId::RuRifle, {900, 60});
    const Weapon& gun = *weaponsOf(yard.vehicle).front();
    while (isOnField(yard.battle, yard.enemy) && !yard.battle.over) {
        refresh(yard.vehicle);
        yard.vehicle.ammo[gun.id] = 9;
        if (!applyOrder(yard.battle, order::Fire{yard.vehicle.id, gun.id, yard.enemy.id})) break;
    }
    const Unit& gunner = *findPerson(yard.battle, 2);
    CHECK(serviceOf(yard.battle, 2)->shots > 0 && serviceOf(yard.battle, 2)->kills == 1 && gunner.kills == 1 && yard.vehicle.kills == 0 && serviceOf(yard.battle, 1)->shots == 0);
    Weapon roof = gun;
    roof.id = WeaponId::Hmg;
    CHECK(marksmanOf(yard.vehicle, gun).uid == 2 && &marksmanOf(yard.vehicle, roof) == &yard.vehicle); // nobody sits up there
}

TEST("whoever drives has brought in the casualty who lies in the back, to a collection point or off the map") {
    for (const bool isOff : {false, true}) {
        Yard yard;
        yard.ally.x = 100;
        yard.man();
        yard.battle.casualties.push_back(lying(50, yard.vehicle));
        if (isOff) {
            yard.battle.plan = Plan{};
            yard.battle.plan->leaveFrom = 1;
            yard.vehicle.z = MH - 5;
            letOut(yard.battle);
            CHECK(yard.battle.away.size() == 1);
        } else {
            yard.battle.collectionPoints = {{{yard.at.x + 60, yard.at.z}, true}};
            CHECK(yard.drive(60));
        }
        CHECK(serviceOf(yard.battle, 1)->broughtIn == 1 && serviceOf(yard.battle, 2)->broughtIn == 0);
        CHECK(std::ranges::count(yard.battle.shared, Shared{Shared::BroughtIn, 1, 9}) == 1);
    }
}

TEST("a vehicle that drives up to a collection point brings the casualty in it to safety") {
    Yard yard;
    yard.ally.x = 100;
    yard.man();
    yard.battle.casualties.push_back(lying(50, yard.vehicle));
    yard.battle.collectionPoints = {{{yard.at.x + 60, yard.at.z}, true}};
    CHECK(yard.drive(60) && yard.battle.casualties[0].isSafe && yard.battle.casualties[0].carrier == 0);
}

TEST("allies fire at it when it moves before their eyes, and no longer once they have been told") {
    int unknown = 0, told = 0;
    for (std::uint32_t seed = 0; seed < 5; seed++) {
        for (const bool isTold : {false, true}) {
            Yard yard;
            yard.battle.rng = seed;
            yard.man();
            if (isTold) CHECK(applyOrder(yard.battle, order::TellAllies{yard.vehicle.id}) && whyNoTelling(yard.battle, yard.vehicle) == Refusal::NotNow);
            const int ally = yard.ally.id;
            const std::optional<Outcome> moved = yard.drive(40);
            CHECK(moved);
            if (moved) (isTold ? told : unknown) += shotsBy(*moved, ally);
        }
    }
    CHECK(unknown >= 5 && told == 0);
}

TEST("allies do not fire at it when the fog hides it from them") {
    const auto shotsIn = [](district::Weather weather) {
        int shots = 0;
        for (std::uint32_t seed = 0; seed < 5; seed++) {
            Yard yard(KindId::Mtlb, KindId::UaGunner); // a machine gun gets into it, and a man has only his eyes
            yard.battle.rng = seed;
            yard.battle.conditions.weather = weather;
            yard.ally.x = yard.at.x; // behind it, where its armour is thin
            yard.ally.z = yard.at.z;
            yard.vehicle.x = yard.driver.x = yard.at.x + 180;
            CHECK(applyOrder(yard.battle, order::Sector{yard.ally.id, WeaponId::Pk, yard.vehicle}));
            CHECK(yard.getIn(yard.driver, 0));
            refresh(yard.vehicle);
            const int ally = yard.ally.id;
            const std::optional<Outcome> moved = yard.drive(200); // from 180 m on, out of sight in fog
            CHECK(moved);
            if (moved) shots += shotsBy(*moved, ally);
        }
        return shots;
    };
    CHECK(shotsIn(district::Weather::Clear) >= 5 && shotsIn(district::Weather::Fog) == 0);
}

TEST("whoever tells them needs a radio that no jammer drowns") {
    Yard yard;
    CHECK(whyNoTelling(yard.battle, yard.gunner) == Refusal::NotNow);
    CHECK(yard.getIn(yard.driver, DRIVER));
    yard.gunner.gear[Item::Radio] = true;
    CHECK(whyNoTelling(yard.battle, yard.gunner) == Refusal::Allowed);
    yard.gunner.isJamming = true;
    CHECK(whyNoTelling(yard.battle, yard.gunner) == Refusal::NoRadio);
    yard.gunner.isJamming = yard.gunner.gear[Item::Radio] = false;
    CHECK(whyNoTelling(yard.battle, yard.gunner) == Refusal::NoRadio);
}

TEST("a hit that comes through hurts somebody inside, who stays in there as a casualty") {
    int down = 0, hurt = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        Yard yard;
        yard.man();
        yard.battle.rng = seed;
        Action action;
        hurtInside(yard.battle, yard.vehicle, Plate::Side, true, action);
        for (const int uid : {1, 2}) hurt += fateOf(yard.battle, uid) != Fate::Unhurt;
        if (yard.battle.casualties.empty()) continue;
        down++;
        CHECK(yard.battle.casualties[0].carrier == yard.vehicle.id && yard.vehicle.riders.size() == 1);
        CHECK(!isManned(yard.vehicle, Station::Drive) || !isManned(yard.vehicle, Station::Gun));
    }
    CHECK(hurt == 40 && down > 10 && down < 40);
}

TEST("when the only one inside is hit at the wheel, the casualty behind him has come as far as the vehicle") {
    int stopped = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        Yard yard;
        CHECK(yard.getIn(yard.driver, DRIVER));
        refresh(yard.vehicle);
        yard.battle.casualties.push_back(lying(50, yard.vehicle));
        yard.battle.rng = seed;
        yard.drive(40);
        if (!isOnField(yard.battle, yard.vehicle)) continue;
        stopped += yard.vehicle.isParked && gap(yard.vehicle, yard.at) > 1;
        for (const Casualty& casualty : yard.battle.casualties) CHECK(gap(casualty, yard.vehicle) < 1);
    }
    CHECK(stopped > 0);
}

TEST("what comes in from the front hits the crew and not whoever sits behind it") {
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        Yard yard;
        CHECK(yard.getIn(yard.driver, DRIVER) && yard.getIn(yard.gunner));
        yard.battle.rng = seed;
        Action action;
        hurtInside(yard.battle, yard.vehicle, Plate::Front, true, action);
        CHECK(fateOf(yard.battle, 1) != Fate::Unhurt && fateOf(yard.battle, 2) == Fate::Unhurt);
    }
}

TEST("whoever has taken it does not run from it when it breaks down, as poor crews do") {
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        Yard yard;
        yard.driver.skill = CONSCRIPT;
        CHECK(yard.getIn(yard.driver, DRIVER));
        yard.battle.rng = seed;
        Action action;
        startPanic(yard.battle, yard.vehicle, action);
        CHECK(isOnField(yard.battle, yard.vehicle) && yard.vehicle.riders.size() == 1);
    }
}

TEST("a prisoner whose guard goes down inside is put out, and the vehicle belongs to nobody") {
    Yard yard;
    yard.enemy.x = yard.gunner.x + 4;
    yard.enemy.z = yard.gunner.z;
    addUnit(yard.battle, 1, KindId::RuRifle, {900, 60});
    const int prisoner = yard.enemy.id;
    Action action;
    giveUp(yard.battle, yard.enemy, action);
    CHECK(applyOrder(yard.battle, order::Capture{yard.gunner.id, prisoner}) && yard.getIn(yard.gunner));
    for (int hit = 0; hit < 20 && yard.vehicle.isTaken; hit++) hurtInside(yard.battle, yard.vehicle, Plate::Side, true, action);
    CHECK(yard.vehicle.isParked && yard.vehicle.riders.empty() && findUnit(yard.battle, prisoner));
}

TEST("when it is destroyed people get out beside the wreck or go down, and when it blows up hardly anybody does") {
    int unhurt = 0, alive = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        Yard yard, torn;
        for (Yard* each : {&yard, &torn}) {
            each->man();
            each->battle.rng = seed;
        }
        yard.destroyIt();
        const Unit* driver = findPerson(yard.battle, 1);
        CHECK(!driver || (isOnField(yard.battle, *driver) && !driver->seat && gap(*driver, yard.at) < 12));
        CHECK(std::ranges::none_of(yard.battle.casualties, [](const Casualty& casualty) { return casualty.carrier != 0; }) && yard.battle.escaped.empty());
        unhurt += fateOf(yard.battle, 1) == Fate::Unhurt;
        Action action;
        killInside(torn.battle, torn.vehicle, .85, action);
        alive += fateOf(torn.battle, 1) != Fate::Dead;
    }
    CHECK(unhurt > 12 && unhurt < 32 && alive < 24);
}

TEST("when nobody on his feet is left inside it belongs to nobody again") {
    Yard yard;
    CHECK(yard.getIn(yard.driver, DRIVER));
    Action action;
    for (int hit = 0; hit < 20 && yard.vehicle.isTaken; hit++) hurtInside(yard.battle, yard.vehicle, Plate::Side, true, action);
    CHECK(yard.vehicle.isParked && !isFighting(yard.vehicle) && whyNoDriving(yard.vehicle) == Refusal::NobodyDrives);
}

TEST("when time runs out the people in a vehicle count, and the vehicle itself does not") {
    const auto winner = [](bool areInside, std::size_t people) {
        Yard yard;
        if (areInside) yard.man();
        yard.vehicle.side = 0;
        Action action;
        destroy(yard.battle, yard.ally, action);
        if (people == 1) destroy(yard.battle, yard.gunner, action);
        addUnit(yard.battle, 1, KindId::RuRifle, {880, 60});
        yard.battle.goal.win = {0, 0};
        yard.battle.goal.limit = 1;
        yard.battle.turn = 2;
        checkVictory(yard.battle);
        return yard.battle.over ? yard.battle.over->winner : -1;
    };
    CHECK(winner(false, 2) == 0 && winner(true, 2) == 0 && winner(false, 1) == 1); // against two
}

TEST("whoever drives off the map in it has left, with everybody inside") {
    Yard yard;
    yard.man();
    yard.battle.plan = Plan{};
    yard.battle.plan->leaveFrom = 1;
    yard.battle.casualties.push_back(lying(50, yard.vehicle));
    yard.vehicle.z = yard.battle.casualties[0].z = MH - 5;
    yard.ally.x = 100;
    letOut(yard.battle);
    CHECK(haveLeft(yard.battle) && yard.battle.away.size() == 1 && takenVehicles(yard.battle).size() == 1);
    CHECK(fateOf(yard.battle, 1) == Fate::Unhurt && fateOf(yard.battle, 2) == Fate::Unhurt && yard.battle.casualties[0].isSafe);
}

TEST("a vehicle that nobody drives leaves the map with nobody") {
    for (const bool isBroken : {false, true}) {
        Yard yard;
        CHECK(yard.getIn(yard.driver, isBroken ? DRIVER : GUNNER));
        yard.vehicle.faults[Fault::Drive] = isBroken;
        yard.battle.plan = Plan{};
        yard.battle.plan->leaveFrom = 1;
        yard.vehicle.z = MH - 5;
        letOut(yard.battle);
        CHECK(yard.battle.away.empty());
    }
}

TEST("a medic in a vehicle is still there, so no leader sets up a collection point in his place") {
    Yard yard;
    yard.gunner.leads = true;
    yard.driver.kind = KindId::UaMedic;
    yard.enemy.x = 100;
    CHECK(whyNoCollectionPoint(yard.battle, yard.gunner) == Refusal::NeedsMedic);
    CHECK(yard.getIn(yard.driver) && whyNoCollectionPoint(yard.battle, yard.gunner) == Refusal::NeedsMedic);
}

TEST("an empty vehicle that was left behind keeps nobody on the field") {
    Yard yard;
    yard.vehicle.side = 0;
    yard.battle.plan = Plan{};
    yard.battle.plan->leaveFrom = 1;
    yard.driver.z = yard.gunner.z = MH - 5;
    letOut(yard.battle);
    CHECK(haveLeft(yard.battle));
}

TEST("squads do not climb into it as into a carrier of their own, and nobody unloads it") {
    Yard yard;
    yard.vehicle.side = 0;
    CHECK(whyNoBoarding(yard.battle, yard.driver, yard.vehicle) == Refusal::CannotCarrySoldiers);
    yard.man();
    CHECK(whyNoUnloading(yard.battle, yard.vehicle, {yard.at.x, yard.at.z + 12}) == Refusal::NobodyAboard);
}

TEST("a battle with a taken vehicle comes to the same end when its orders are played again") {
    Yard first;
    first.battle.plan = Plan{};
    Battle again = first.battle;
    const int driver = first.driver.id;
    CHECK(first.getIn(first.driver, DRIVER) && first.getIn(first.gunner, GUNNER) && first.drive(50));
    CHECK(applyOrder(first.battle, order::GetOut{first.vehicle.id, driver, {first.vehicle.x, first.vehicle.z + 10}}) && applyOrder(first.battle, order::End{}));
    CHECK(replay(again, first.battle.orders) && textOf(again) == textOf(first.battle));
}
