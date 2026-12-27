#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using enum SoldierTrait;

namespace {

constexpr BatteryId OWN = BatteryId::Mortar60, PLATOON = BatteryId::Mortars82, GUNS = BatteryId::Howitzers155;

/** A gunner with a 60 mm mortar, his helper 60 m from everybody else, a leader who watches, and an enemy far in front. The guns behind the map answer. */
struct Position {
    Battle battle = scene({{0, KindId::UaRifle, openField().x, openField().z}, {0, KindId::UaRifle, openField().x, openField().z + 4}, {0, KindId::UaLeader, openField().x + 20, openField().z}, {1, KindId::RuRifle, openField().x + 170, openField().z}, {1, KindId::RuRifle, 900, 60}});
    int gunner = unitAt(battle, 0).id, helper = unitAt(battle, 1).id, leader = unitAt(battle, 2).id, enemy = unitAt(battle, 3).id;
    Point at = unitAt(battle, 3);

    Position() {
        Kit tube = kitOf(KindId::UaRifle), rounds = tube;
        tube.extras = {WeaponId::Mortar60};
        tube.ammo[WeaponId::Law] = rounds.ammo[WeaponId::Law] = 0;
        tube.ammo[WeaponId::Mortar60] = 1;
        rounds.ammo[WeaponId::Mortar60] = 5;
        rounds.ammo[WeaponId::Mortar60Smoke] = 2;
        equip(unit(gunner), tube);
        equip(unit(helper), rounds);
        for (const int id : {gunner, helper, leader}) {
            unit(id).uid = id;
            unit(id).points = poolOf(unit(id));
        }
        battle.support = {{PLATOON, 0, REGULAR, 2, 0}, {GUNS, 0, REGULAR, 1, 0}};
        enlist(battle);
    }
    Unit& unit(int id) { return *findUnit(battle, id); }
    std::optional<Outcome> call(int by, BatteryId battery, bool isSmoke = false, bool isConfirmed = false) { return applyOrder(battle, order::CallFire{by, battery, isSmoke, at, isConfirmed}); }
    Refusal why(int by, BatteryId battery, bool isSmoke = false) { return whyNoFireCall(battle, unit(by), battery, isSmoke, at); }
    /** The turns of both sides, until the next round has begun. */
    std::vector<Event> nextRound() {
        std::vector<Event> events;
        for (const int turn = battle.turn; battle.turn == turn && !battle.over;) {
            std::optional<Outcome> outcome = applyOrder(battle, order::End{});
            events.insert(events.end(), outcome->events.begin(), outcome->events.end());
        }
        return events;
    }
};

std::vector<Point> blastsIn(const std::vector<Event>& events) {
    std::vector<Point> places;
    for (const Event& event : events) {
        if (const event::Blast* blast = std::get_if<event::Blast>(&event)) places.push_back(blast->at);
    }
    return places;
}

double missOf(const std::vector<Point>& places, Point at) {
    double sum = 0;
    for (const Point place : places) sum += gap(place, at);
    return sum / static_cast<double>(places.size());
}

/** Metres that the first and the third round of a mortar are off, on average. */
std::pair<double, double> shooting(int crew, Traits observer, int rank = REGULAR) {
    double first = 0, third = 0;
    constexpr int RUNS = 60;
    for (std::uint32_t seed = 0; seed < RUNS; seed++) {
        Position position;
        position.battle.rng = seed * 7919;
        position.unit(position.gunner).skill = crew;
        position.unit(position.gunner).traits = traitsOf({MortarMan});
        position.unit(position.leader).skill = rank;
        position.unit(position.leader).traits = observer;
        for (const int other : {position.gunner, position.helper}) position.unit(other).z += 400; // out of sight of the target, so the leader watches
        Unit& gunner = position.unit(position.gunner);
        for (int round = 1; round <= 3; round++) {
            gunner.points = 10;
            const std::optional<Outcome> outcome = position.call(gunner.id, OWN);
            CHECK(outcome && blastsIn(outcome->events).size() == 1);
            (round == 1 ? first : third) += round == 2 || !outcome ? 0 : missOf(blastsIn(outcome->events), position.at);
        }
    }
    return {first / RUNS, third / RUNS};
}

} // namespace

// ── The mortar of the group ──

TEST("a 60 mm mortar takes two people: one fires, the other hands him the rounds, and alone it goes at half the pace") {
    Position position;
    const double pool = position.unit(position.gunner).points;
    CHECK(position.call(position.gunner, OWN) && position.unit(position.helper).ammo[WeaponId::Mortar60] == 4 && position.unit(position.gunner).ammo[WeaponId::Mortar60] == 1);
    CHECK(isNear(position.unit(position.gunner).points, pool - 4) && position.unit(position.gunner).loud);
    position.unit(position.helper).pressure = 100; // pinned
    CHECK(fireCallCost(position.battle, position.unit(position.gunner), OWN, false) == 8);
    position.unit(position.helper).pressure = 0;
    position.unit(position.helper).z += 30;
    CHECK(fireCallCost(position.battle, position.unit(position.gunner), OWN, false) == 8 && position.why(position.gunner, OWN) == Refusal::NotEnoughTime);
    position.unit(position.gunner).points = 8;
    CHECK(position.call(position.gunner, OWN) && position.unit(position.gunner).ammo[WeaponId::Mortar60] == 0);
    position.unit(position.gunner).points = 8;
    CHECK(position.why(position.gunner, OWN) == Refusal::NoneLeft);
}

TEST("its tube and its rounds weigh what they weigh, both keep their rifles, and nobody fires it like a rifle") {
    Position position;
    Unit& gunner = position.unit(position.gunner);
    const double before = loadOf(gunner);
    gunner.extras.clear();
    gunner.ammo[WeaponId::Mortar60] = 0;
    CHECK(isNear(before - loadOf(gunner), 6.6 + 2) && weaponOf(gunner, WeaponId::Ak) && position.why(position.gunner, OWN) == Refusal::NotNow);
    const Unit& helper = position.unit(position.helper);
    CHECK(isNear(loadOf(helper) - loadOf(gunner), 5 * 2 + 2 * 1.68) && weaponOf(helper, WeaponId::Ak));
    Position other;
    CHECK(whyNoWeapon(other.unit(other.gunner), *weaponOf(other.unit(other.gunner), WeaponId::Mortar60)) == Refusal::IsCalled);
    CHECK(!applyOrder(other.battle, order::Fire{other.gunner, WeaponId::Mortar60, other.at}));
}

TEST("it has a least and a greatest distance, fires over cover, not out of a dugout, and only where somebody sees") {
    Position position;
    position.at = {openField().x + 30, openField().z};
    CHECK(position.why(position.gunner, OWN) == Refusal::TooClose);
    position.at = {openField().x + 700, openField().z};
    CHECK(position.why(position.gunner, OWN) == Refusal::OutOfRange);
    position.at = unitAt(position.battle, 3);
    CHECK(position.why(position.gunner, OWN) == Refusal::Allowed);
    position.unit(position.gunner).z += 400;
    position.unit(position.helper).z += 400;
    CHECK(!hasLine(position.battle, position.unit(position.gunner), position.at) || gap(position.unit(position.gunner), position.at) > 240);
    CHECK(position.why(position.gunner, OWN) == Refusal::Allowed && observerFor(position.battle, position.unit(position.gunner), OWN, position.at)->id == position.leader);
    position.unit(position.leader).gear[Item::Radio] = false;
    CHECK(position.why(position.gunner, OWN) == Refusal::NotInSight);
    position.unit(position.leader).gear[Item::Radio] = true;
    position.battle.works = {{position.unit(position.gunner), WorkKind::Dugout, 0, 0}};
    CHECK(position.why(position.gunner, OWN) == Refusal::RoofOverhead);
}

TEST("the observer brings the rounds nearer, and the crew keeps them together") {
    const auto [first, third] = shooting(REGULAR, {});
    CHECK(first > 25 && first < 55 && third < first * .55);
    const auto [sharpFirst, sharpThird] = shooting(REGULAR, traitsOf({ForwardObserver}));
    CHECK(sharpFirst < first * .7 && sharpThird < third * .85);
    CHECK(shooting(REGULAR, {}, CONSCRIPT).first > first * 1.2);
    CHECK(shooting(ELITE, traitsOf({ForwardObserver})).second < shooting(CONSCRIPT, traitsOf({ForwardObserver})).second * .75);
}

TEST("a mortar man keeps the rounds closer together than somebody of his rank who has not learned it") {
    const auto spreadOf = [](Traits traits) {
        double sum = 0;
        for (std::uint32_t seed = 0; seed < 100; seed++) {
            Position position;
            position.battle.rng = seed * 7919;
            position.unit(position.gunner).traits = traits;
            const std::optional<Outcome> outcome = position.call(position.gunner, OWN);
            const Laying& laying = *position.unit(position.gunner).laying;
            sum += missOf(blastsIn(outcome->events), {laying.at.x + laying.off.x, laying.at.z + laying.off.z});
        }
        return sum / 100;
    };
    CHECK(spreadOf(traitsOf({MortarMan})) < spreadOf({}) * .95);
}

TEST("whoever is near the rounds goes down, and what they kill counts for the gunner, but nobody of ours") {
    int kills = 0, lost = 0;
    for (std::uint32_t seed = 0; seed < 60; seed++) {
        for (const bool isOnUs : {false, true}) {
            Position position;
            position.battle.rng = seed * 7919;
            Unit& gunner = position.unit(position.gunner);
            if (isOnUs) position.at = position.unit(position.leader), gunner.x -= 60, position.unit(position.helper).x -= 60;
            gunner.laying = Laying{observerFor(position.battle, gunner, OWN, position.at)->id, position.at, {}, gunner}; // aimed as well as can be
            position.unit(position.enemy).posture = Posture::Stand;
            CHECK(position.call(position.gunner, OWN, false, true));
            const Unit* enemy = findUnit(position.battle, position.enemy);
            const int counted = serviceOf(position.battle, position.gunner)->kills;
            if (isOnUs) lost += !findUnit(position.battle, position.leader);
            else CHECK(!enemy || enemy->posture != Posture::Stand);
            CHECK(counted == (!isOnUs && !enemy));
            kills += counted;
        }
    }
    CHECK(kills > 30 && kills < 60 && lost > 15);
}

TEST("a correction is lost with the observer, when the place is another, and when the mortar moves") {
    const auto errorAfter = [](auto&& change) {
        double sum = 0;
        for (std::uint32_t seed = 0; seed < 40; seed++) {
            Position position;
            position.battle.rng = seed * 7919;
            for (int round = 0; round < 4; round++) {
                position.unit(position.gunner).points = 10;
                if (round == 3) change(position);
                position.call(position.gunner, OWN);
            }
            sum += math::hypot(position.unit(position.gunner).laying->off.x, position.unit(position.gunner).laying->off.z);
        }
        return sum / 40;
    };
    const double settled = errorAfter([](Position&) {});
    CHECK(settled < 8);
    CHECK(errorAfter([](Position& position) { position.at.x -= 60; }) > settled * 3);
    CHECK(errorAfter([](Position& position) { position.at.x -= 15; }) < settled * 1.5);
    CHECK(errorAfter([](Position& position) { position.unit(position.gunner).laying->observer = 999; }) > settled * 3);
    CHECK(errorAfter([](Position& position) { position.unit(position.gunner).laying->gun.x -= 20; }) > settled * 3);
}

TEST("smoke from the mortar hides the place, and hurts nobody") {
    Position position;
    const std::optional<Outcome> outcome = position.call(position.gunner, OWN, true);
    CHECK(outcome && blastsIn(outcome->events).empty() && position.battle.smokes.size() == 1 && position.unit(position.helper).ammo[WeaponId::Mortar60Smoke] == 1);
}

// ── Through the picture of a drone ──

TEST("fire is called best through a fixed wing, decently through a quadcopter, and badly through an attack drone") {
    const auto errorWith = [](KindId kind) {
        Battle battle = scene({{0, KindId::UaPilot, 60, 1300}, {1, KindId::RuRifle, openField().x + 100, openField().z}, {0, kind, openField().x + 60, openField().z}});
        unitAt(battle, 2).pilot = unitAt(battle, 0).id;
        battle.support = {{PLATOON, 0, REGULAR, 1, 0}};
        CHECK(whyNoFireCall(battle, unitAt(battle, 2), PLATOON, false, unitAt(battle, 1)) == Refusal::Allowed);
        return errorOf(battle, unitAt(battle, 0), unitAt(battle, 1));
    };
    const double attack = errorWith(KindId::Fpv), quad = errorWith(KindId::Quad), wing = errorWith(KindId::Leleka);
    CHECK(wing < quad * .7 && quad < attack * .7 && isNear(errorWith(KindId::Ghoul), attack));
}

TEST("a pilot with his goggles on sees nothing else, and the call is what his drone does in its turn") {
    Position position;
    Unit& pilot = addUnit(position.battle, 0, KindId::UaPilot, position.unit(position.leader));
    const double error = errorOf(position.battle, pilot, position.at);
    Unit& drone = addUnit(position.battle, 0, KindId::Fpv, {position.at.x - 30, position.at.z});
    drone.pilot = pilot.id;
    joinGroup(position.battle, drone, pilot, Reason::Launched);
    CHECK(errorOf(position.battle, pilot, position.at) > error * 1.5);
    CHECK(position.why(drone.id, PLATOON) == Refusal::Allowed && position.call(drone.id, PLATOON, true) && position.why(drone.id, PLATOON) == Refusal::ActionUsed);
}

TEST("whoever sits beside the pilot sees his picture and can call the fire") {
    Position position;
    Unit& pilot = addUnit(position.battle, 0, KindId::UaPilot, {60, 1300});
    addUnit(position.battle, 0, KindId::Quad, {position.at.x - 30, position.at.z}).pilot = pilot.id;
    Unit& leader = position.unit(position.leader);
    leader.x = 66;
    leader.z = 1300;
    CHECK(position.why(position.leader, PLATOON) == Refusal::Allowed);
    leader.x = 90;
    CHECK(position.why(position.leader, PLATOON) == Refusal::NotInSight);
}

// ── Guns behind the map ──

TEST("the platoon answers a round later, the howitzers after two, and each fires until it is through") {
    for (const auto& [battery, delay, rounds, salvos] : {std::tuple{PLATOON, 1, 3u, 3}, std::tuple{GUNS, 2, 3u, 2}}) {
        Position position;
        position.unit(position.enemy).z += 100;
        CHECK(position.call(position.leader, battery, false, true) && isNear(position.unit(position.leader).points, poolOf(position.unit(position.leader)) - 4));
        for (int round = 1; round < delay; round++) CHECK(blastsIn(position.nextRound()).empty());
        for (int salvo = 0; salvo < salvos; salvo++) CHECK(blastsIn(position.nextRound()).size() == rounds);
        CHECK(blastsIn(position.nextRound()).empty() && position.battle.missions.empty());
        CHECK(serviceOf(position.battle, position.leader)->firesCalled == 1);
    }
}

TEST("a clear voice gets an answer sooner") {
    Position position;
    position.unit(position.leader).traits = traitsOf({ClearVoice});
    CHECK(position.call(position.leader, GUNS, false, true) && position.battle.missions[0].due == position.battle.turn + 1);
}

TEST("from the call on they are busy for everybody else, and in the end they have nothing left") {
    Position position;
    CHECK(position.why(position.helper, PLATOON) == Refusal::Allowed && position.call(position.leader, PLATOON, true));
    CHECK(position.why(position.helper, PLATOON) == Refusal::BatteryBusy && position.why(position.leader, PLATOON) == Refusal::Allowed);
    for (int round = 0; round < 3; round++) position.nextRound();
    for (int round = 0; round < 2; round++) {
        CHECK(position.why(position.leader, PLATOON) == Refusal::BatteryBusy);
        position.nextRound();
    }
    CHECK(position.why(position.leader, PLATOON) == Refusal::Allowed && position.call(position.leader, PLATOON, true));
    for (int round = 0; round < 5; round++) position.nextRound();
    CHECK(position.why(position.leader, PLATOON) == Refusal::NoneLeft && position.why(position.leader, BatteryId::Mortar60) == Refusal::NotNow);
    position.battle.support.clear();
    CHECK(position.why(position.leader, PLATOON) == Refusal::NotNow);
}

TEST("without a radio, or where a jammer runs, nobody answers, and nobody calls with a friend on his shoulders") {
    Position position;
    position.unit(position.leader).gear[Item::Radio] = false;
    CHECK(position.why(position.leader, PLATOON) == Refusal::NoRadio);
    position.unit(position.leader).gear[Item::Radio] = true;
    position.unit(position.leader).carrying = 99;
    CHECK(position.why(position.leader, PLATOON) == Refusal::HandsFull);
    position.unit(position.leader).carrying = 0;
    CHECK(position.call(position.leader, PLATOON, true));
    position.unit(position.helper).isJamming = true;
    CHECK(position.why(position.leader, PLATOON) == Refusal::NoRadio && !applyOrder(position.battle, order::CeaseFire{position.leader}));
    const Point off = position.battle.missions[0].laying.off;
    for (int round = 0; round < 2; round++) position.nextRound();
    CHECK(position.battle.missions[0].salvos == 1 && gap(position.battle.missions[0].laying.off, off) == 0);
}

TEST("as long as the observer is up he corrects every salvo, and he can shift the fire or end it") {
    double watched = 0, blind = 0;
    for (std::uint32_t seed = 0; seed < 40; seed++) {
        for (const bool isUp : {true, false}) {
            Position position;
            position.battle.rng = seed * 7919;
            position.unit(position.enemy).z += 150;
            position.call(position.leader, PLATOON, false, true);
            if (!isUp) position.unit(position.leader).pressure = 100;
            for (int round = 0; round < 3; round++) {
                if (!isUp) position.unit(position.leader).pressure = 100;
                const std::vector<Point> places = blastsIn(position.nextRound());
                if (round == 2) (isUp ? watched : blind) += missOf(places, position.at);
            }
        }
    }
    CHECK(watched < blind * .7);

    Position position;
    CHECK(position.call(position.leader, PLATOON, true));
    const double points = position.unit(position.leader).points;
    position.at.x -= 80;
    CHECK(position.call(position.leader, PLATOON, true) && isNear(position.unit(position.leader).points, points - 2) && position.battle.missions.size() == 1 && position.battle.support[0].missions == 1);
    CHECK(gap(position.battle.missions[0].laying.at, position.at) == 0);
    CHECK(applyOrder(position.battle, order::CeaseFire{position.leader}) && position.battle.missions.empty() && !applyOrder(position.battle, order::CeaseFire{position.leader}));
}

TEST("shifting the fire a little before anything has fallen does not make it any better") {
    Position position;
    CHECK(position.call(position.leader, GUNS, true));
    const Point off = position.battle.missions[0].laying.off;
    position.at.x -= 10;
    CHECK(position.call(position.leader, GUNS, true) && gap(position.battle.missions[0].laying.off, off) == 0);
    CHECK(gap(position.battle.missions[0].laying.at, position.at) == 0);
}

TEST("a call is a correction once its observer has seen rounds fall there, and not before") {
    Position position;
    const auto isCorrected = [&](int by, BatteryId battery) { return isCorrection(position.battle, position.unit(by), battery, position.at); };
    CHECK(position.call(position.gunner, OWN, true) && isCorrected(position.gunner, OWN));
    CHECK(position.call(position.leader, PLATOON, true) && !isCorrected(position.leader, PLATOON));
    position.nextRound();
    CHECK(isCorrected(position.leader, PLATOON) && !isCorrected(position.helper, PLATOON));
    position.at.x -= 60;
    CHECK(!isCorrected(position.gunner, OWN) && !isCorrected(position.leader, PLATOON));
}

// ── Danger close ──

TEST("fire on people of one's own is a warning first, changes nothing, and is carried out when it is confirmed") {
    Position position;
    position.at = {openField().x + 80, openField().z};
    const std::string before = textOf(position.battle);
    const std::optional<Outcome> warning = position.call(position.leader, GUNS);
    CHECK(warning && warning->events.size() == 1 && textOf(position.battle) == before && position.battle.orders.empty());
    const event::DangerClose* danger = std::get_if<event::DangerClose>(&warning->events[0]);
    CHECK(danger && std::ranges::find(danger->inside, position.leader) != danger->inside.end() && std::ranges::find(danger->inside, position.enemy) == danger->inside.end());
    CHECK(position.call(position.leader, GUNS, false, true) && position.battle.missions.size() == 1);
    Position far;
    CHECK(dangerClose(far.battle, far.unit(far.leader), PLATOON, far.at).empty() && far.call(far.leader, PLATOON) && far.battle.missions.size() == 1);
}

TEST("before the rounds fall the own people near them get down") {
    Position position;
    position.at = {openField().x + 60, openField().z};
    position.call(position.leader, PLATOON, false, true);
    for (const int id : {position.gunner, position.leader}) position.unit(id).posture = Posture::Stand;
    const std::vector<Event> events = position.nextRound();
    const auto placeOf = [&](auto&& isIt) { return std::ranges::find_if(events, isIt) - events.begin(); };
    const auto firstBlast = placeOf([](const Event& event) { return std::holds_alternative<event::Blast>(event); });
    const auto down = placeOf([&](const Event& event) {
        const event::Reacted* reacted = std::get_if<event::Reacted>(&event);
        return reacted && reacted->unit == position.leader && reacted->instinct == Instinct::HitTheDeck;
    });
    CHECK(down < firstBlast && firstBlast < std::ssize(events));
}

TEST("any number of the group can bring a mortar, and a battle with called fire comes to the same from its orders") {
    const Position start;
    Position played = start;
    for (const int id : {played.gunner, played.helper, played.leader}) {
        played.unit(id).extras = {WeaponId::Mortar60};
        played.unit(id).ammo[WeaponId::Mortar60] = 3;
        CHECK(played.why(id, OWN) == Refusal::Allowed);
    }
    Position again = played;
    for (int round = 0; round < 3 && !played.battle.over; round++) {
        for (const int id : {played.gunner, played.helper, played.leader}) {
            if (findUnit(played.battle, id)) played.call(id, OWN, false, true);
        }
        if (round == 0) played.call(played.leader, PLATOON, true);
        played.nextRound();
    }
    CHECK(replay(again.battle, played.battle.orders) && textOf(again.battle) == textOf(played.battle));
}

TEST("before a place is chosen a call is refused only for what would stop it anywhere") {
    Position position;
    Unit& leader = position.unit(position.leader);
    const auto why = [&](int by, BatteryId battery) { return whyNoFireCall(position.battle, position.unit(by), battery, false); };
    CHECK(why(position.leader, PLATOON) == Refusal::Allowed && why(position.gunner, OWN) == Refusal::Allowed);
    CHECK(why(position.leader, OWN) == Refusal::NotNow); // he has no tube
    position.at = position.unit(position.gunner);
    CHECK(position.why(position.gunner, OWN) == Refusal::TooClose && why(position.gunner, OWN) == Refusal::Allowed);
    leader.points = 1;
    CHECK(why(position.leader, PLATOON) == Refusal::NotEnoughTime);
    leader.gear[Item::Radio] = false;
    CHECK(why(position.leader, PLATOON) == Refusal::NoRadio);
}

TEST("only whoever has called fire can end it, and only over the radio") {
    Position position;
    CHECK(whyNoCeaseFire(position.battle, position.unit(position.leader)) == Refusal::NotNow);
    CHECK(position.call(position.leader, PLATOON, false, true));
    CHECK(whyNoCeaseFire(position.battle, position.unit(position.leader)) == Refusal::Allowed);
    CHECK(whyNoCeaseFire(position.battle, position.unit(position.helper)) == Refusal::NotNow);
    position.unit(position.helper).isJamming = true;
    CHECK(whyNoCeaseFire(position.battle, position.unit(position.leader)) == Refusal::NoRadio);
}
