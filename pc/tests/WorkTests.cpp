#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr double EAST = 1.5708;

/** One of ours in the open field, and an enemy so many metres to the east of him. */
Battle facingEast(double metres = 100) {
    const auto [x, z] = openField();
    return scene({{0, KindId::UaRifle, x, z, EAST}, {1, KindId::RuRifle, x + metres, z, -EAST}});
}

double chanceOn(const Battle& battle, const Unit& target, const Unit& shooter) { return hitChance(battle, shooter, weapon(KindId::RuRifle, WeaponId::Ak), target); }

/** Three drones come for three of ours, one after the other. How many are still up? */
int survivorsOf(const std::vector<Work>& works, std::uint32_t seed) {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaPilot, x, z}, {0, KindId::UaLeader, x + 12, z}, {0, KindId::UaRifle, x + 20, z}, {1, KindId::RuRifle, 900, 60}});
    battle.works = works;
    battle.side = 1;
    std::uint32_t dice = seed;
    for (int drone = 0; drone < 3; drone++) {
        std::vector<Unit*> ours;
        for (Unit& unit : battle.units) {
            if (unit.side == 0) ours.push_back(&unit);
        }
        if (ours.empty()) break;
        const Unit& hunted = *ours[static_cast<std::size_t>(random(dice) * static_cast<double>(ours.size()))];
        const double angle = random(dice) * 6.28;
        Unit& diver = addUnit(battle, 1, KindId::Ghoul, {hunted.x + math::sin(angle) * 40, hunted.z + math::cos(angle) * 40});
        const Weapon& dive = kindOf(diver).weapons[0];
        Action action;
        shoot(battle, diver, dive, seen(battle, 1, hunted) ? Target(hunted) : Target(Point(hunted)), 1, Occasion::OwnTurn, action);
    }
    return static_cast<int>(std::ranges::count(battle.units, 0, &Unit::side));
}

} // namespace

TEST("a scrape takes two turns, and then helps whoever lies in it against fire and fragments") {
    Battle battle = facingEast();
    Unit& ours = unitAt(battle, 0);
    ours.posture = Posture::Prone;
    const double open = chanceOn(battle, ours, unitAt(battle, 1));
    const std::optional<Outcome> first = applyOrder(battle, order::Dig{ours.id});
    CHECK(first && !std::get<event::Dug>(first->events[0]).isDone && ours.points == 0 && whyNoDigging(battle, ours) == Refusal::NotEnoughTime);
    const double half = chanceOn(battle, ours, unitAt(battle, 1));
    refresh(ours);
    const std::optional<Outcome> second = applyOrder(battle, order::Dig{ours.id});
    CHECK(second && std::get<event::Dug>(second->events[0]).isDone && whyNoDigging(battle, ours) == Refusal::AlreadyDugIn);
    const double done = chanceOn(battle, ours, unitAt(battle, 1));
    CHECK(done < half && half < open && isNear(done / open, .55, .01));
    CHECK(coverFrom(battle, ours, unitAt(battle, 1), Posture::Stand) == 0);
    CHECK(stopsBlast(battle, ours, Posture::Prone, {ours.x + 6, ours.z}, false, false) == .5);
}

TEST("a scrape stays on the map for whoever comes after, and a field engineer digs it faster") {
    Battle battle = facingEast();
    Unit& ours = unitAt(battle, 0);
    ours.traits[SoldierTrait::FieldEngineer] = true;
    applyOrder(battle, order::Dig{ours.id});
    CHECK(battle.works.size() == 1 && battle.works[0].left == 0);
    ours.z += 40;
    Unit& next = addUnit(battle, 0, KindId::UaGunner, battle.works[0]);
    CHECK(coverFrom(battle, next, unitAt(battle, 1), Posture::Prone) > .4);
}

TEST("nobody digs in a road, a house or a trench") {
    const Map& map = *mapOf(MapId::Village);
    Battle battle = newBattle(mapOf(MapId::Village), Faction::UA, 1);
    Unit& man = addUnit(battle, 0, KindId::UaRifle, map.trenches[0][0]);
    CHECK(whyNoDigging(battle, man) == Refusal::AlreadyDugIn);
    for (int cell = 0; cell < Grid<Ground>::CELLS; cell++) {
        if (map.kinds[cell] != Ground::Road) continue;
        const Point at = cellCentre(cell);
        man.x = at.x;
        man.z = at.z;
        break;
    }
    CHECK(whyNoDigging(battle, man) == Refusal::GroundTooHard);
}

TEST("out of a dugout and into it there is only the entrance") {
    Battle battle = facingEast(30);
    Unit &ours = unitAt(battle, 0), &enemy = unitAt(battle, 1);
    for (const double entrance : {EAST, -EAST}) {
        battle.works = {{ours, WorkKind::Dugout, entrance, 0}};
        const bool isOpen = entrance == EAST;
        CHECK(seen(battle, 1, ours) == isOpen && seen(battle, 0, enemy) == isOpen && hasLine(battle, enemy, ours) == isOpen);
    }
    battle.works = {{ours, WorkKind::Dugout, EAST, 0}};
    enemy.x = ours.x + 90;
    CHECK(!seen(battle, 1, ours) && seen(battle, 0, enemy)); // it is dark in there
    ours.loud = true;
    CHECK(seen(battle, 1, ours));
}

TEST("a dugout stops what strikes its roof, less what bursts at the door, and nothing that comes in") {
    Battle battle = facingEast();
    const Unit& ours = unitAt(battle, 0);
    battle.works = {{ours, WorkKind::Dugout, EAST, 0}};
    const auto stopped = [&](double ahead, bool cameIn) { return stopsBlast(battle, ours, Posture::Stand, {ours.x + ahead, ours.z}, false, cameIn); };
    CHECK(stopped(0, false) > .9 && stopped(-7, false) > .9 && stopped(7, false) < .6 && stopped(0, true) == 0);
    for (const auto& [kind, id] : {std::pair{KindId::Ghoul, WeaponId::Dive}, std::pair{KindId::Msta, kindOf(KindId::Msta).weapons[0].id}}) {
        Battle struck = battle;
        Action action;
        explode(struck, weapon(kind, id), ours, action);
        CHECK(struck.works.empty() == (kind == KindId::Msta));
    }
}

TEST("a pilot below ground sends his drone out through the entrance") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaPilot, x + 60, z}, {1, KindId::RuRifle, 900, 60}});
    battle.works = {{{x + 60, z}, WorkKind::Dugout, EAST, 0}};
    CHECK(applyOrder(battle, order::Launch{unitAt(battle, 0).id}) && unitAt(battle, 2).x > x + 60 + 10);
}

TEST("a team in a trench with its pilot below ground lives through a drone attack far better than one in the open") {
    const auto [x, z] = openField();
    const std::vector<Work> dugIn = {{{x, z}, WorkKind::Dugout, 0, 0}, {{x + 12, z}, WorkKind::Trench, 0, 0}, {{x + 20, z}, WorkKind::Trench, 0, 0}};
    int inTheOpen = 0, below = 0; // people lost
    for (std::uint32_t seed = 1; seed <= 40; seed++) {
        inTheOpen += 3 - survivorsOf({}, seed);
        below += 3 - survivorsOf(dugIn, seed);
    }
    CHECK(inTheOpen > 40 && below * 5 < inTheOpen);
}
