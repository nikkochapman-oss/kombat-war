#include "Kombat/Leaving.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** Three of the enemy who belong together, 20 m from one of ours. Another one of his fights on far away. */
struct Corner {
    Point at = openField();
    Battle battle = scene({{0, KindId::UaRifle, at.x, at.z, 1.5708}, {0, KindId::UaRifle, 100, 1300}, {1, KindId::RuRifle, at.x + 20, at.z, -1.5708}, {1, KindId::RuRifle, at.x + 20, at.z + 8, -1.5708}, {1, KindId::RuRifle, at.x + 20, at.z + 16, -1.5708}, {1, KindId::RuRifle, 900, 60}});
    Unit &ours = unitAt(battle, 0), &other = unitAt(battle, 1), &man = unitAt(battle, 2);

    explicit Corner(int skill = CONSCRIPT) {
        battle.plan = Plan{};
        for (std::size_t i = 2; i < 5; i++) {
            PlannedUnit member = planned({500, 500}, KindId::RuRifle);
            member.band = 1;
            battle.plan->forces[1].push_back(member);
            unitAt(battle, i).band = 1;
            unitAt(battle, i).follows = man.id;
            unitAt(battle, i).skill = skill;
        }
    }
    /** The other two are gone, and one of them led: it is always the last of the three who is left. */
    void breakIt() {
        Action action;
        man.follows = 999;
        destroy(battle, unitAt(battle, 4), action);
        destroy(battle, unitAt(battle, 3), action);
    }
    /** In how many of 100 such moments does he put his hands up? */
    int givesUp() const {
        int times = 0;
        for (std::uint32_t seed = 0; seed < 100; seed++) {
            Battle copy = battle;
            copy.rng = seed;
            Outcome outcome;
            loseHope(copy, outcome);
            times += findUnit(copy, man.id)->hasGivenUp;
        }
        return times;
    }
};

} // namespace

TEST("nobody gives up only because one of ours stands in front of him") {
    const Corner corner;
    CHECK(corner.givesUp() == 0);
}

TEST("a conscript whose group is broken, whose leader is gone and who is alone may give up, and is likelier to when he is hurt as well") {
    Corner corner;
    corner.breakIt();
    const int unhurt = corner.givesUp();
    corner.man.isHurt = true;
    CHECK(unhurt > 25 && unhurt < 55 && corner.givesUp() > unhurt + 5);
}

TEST("good troops need more reasons, and the best of them hardly ever have enough") {
    Corner regular(REGULAR), seasoned(SEASONED), elite(ELITE);
    for (Corner* corner : {&regular, &seasoned, &elite}) corner->breakIt();
    CHECK(regular.givesUp() == 0);
    for (Corner* corner : {&regular, &seasoned, &elite}) corner->man.isHurt = true;
    CHECK(regular.givesUp() > 0 && seasoned.givesUp() == 0);
    for (Corner* corner : {&regular, &seasoned, &elite}) corner->man.pressure = 100;
    CHECK(seasoned.givesUp() > 0 && elite.givesUp() == 0);
}

TEST("an empty rifle is a reason, and so are two of ours on both sides of him") {
    Corner empty(REGULAR), caught(REGULAR);
    for (Corner* corner : {&empty, &caught}) corner->breakIt();
    CHECK(empty.givesUp() == 0);
    empty.man.loaded[WeaponId::Ak] = empty.man.ammo[WeaponId::Ak] = 0;
    caught.other.x = caught.man.x + 20;
    caught.other.z = caught.man.z;
    CHECK(empty.givesUp() > 0 && caught.givesUp() > 0);
}

TEST("he needs somebody in front of him to give up to: not far away, not pinned and not in fog") {
    Corner corner;
    corner.breakIt();
    corner.man.isHurt = true;
    CHECK(corner.givesUp() > 0);
    corner.ours.pressure = 100;
    CHECK(corner.givesUp() == 0);
    corner.ours.pressure = 0;
    corner.ours.x -= 40;
    CHECK(corner.givesUp() == 0);
}

TEST("the player's own people never give up, whatever happens to them") {
    Corner corner;
    corner.breakIt();
    corner.ours.isHurt = true;
    corner.ours.pressure = 100;
    corner.ours.skill = CONSCRIPT;
    corner.ours.loaded[WeaponId::Ak] = corner.ours.ammo[WeaponId::Ak] = 0;
    corner.man.x = corner.ours.x + 10;
    for (std::uint32_t seed = 0; seed < 100; seed++) {
        Battle copy = corner.battle;
        copy.rng = seed;
        Outcome outcome;
        loseHope(copy, outcome);
        CHECK(!findUnit(copy, corner.ours.id)->hasGivenUp);
    }
}

TEST("it happens when the player ends his turn, and the view is told") {
    int told = 0;
    for (std::uint32_t seed = 0; seed < 30; seed++) {
        Corner corner;
        corner.breakIt();
        corner.man.isHurt = true;
        corner.battle.rng = seed;
        const std::optional<Outcome> outcome = applyOrder(corner.battle, order::End{});
        told += static_cast<int>(std::ranges::count_if(outcome->events, [&](const Event& event) { return std::holds_alternative<event::GaveUp>(event); }));
        CHECK(!findUnit(corner.battle, corner.man.id)->hasGivenUp || !isActive(corner.battle, corner.man));
    }
    CHECK(told > 5 && told < 30);
}

TEST("whoever has given up is seen from far away, however low he is") {
    const auto [x, z] = openField();
    Battle battle = scene({{0, KindId::UaRifle, x, z}, {1, KindId::RuRifle, x + 190, z}, {1, KindId::RuRifle, 900, 60}});
    Unit& man = unitAt(battle, 1);
    man.posture = Posture::Crouch;
    CHECK(!seen(battle, 0, man));
    Action action;
    giveUp(battle, man, action);
    CHECK(seen(battle, 0, man));
    applyOrder(battle, order::End{});
    applyOrder(battle, order::End{});
    CHECK(seen(battle, 0, man));
}

TEST("nobody of ours or of our allies fires at him by reaction, nor does suppressing fire count him") {
    Corner corner;
    Action action;
    giveUp(corner.battle, corner.man, action);
    corner.ours.isAllied = true;
    CHECK(!readyWeapon(corner.battle, corner.ours, corner.man));
    corner.man.pressure = 0;
    CHECK(applyOrder(corner.battle, order::Suppress{corner.ours.id, WeaponId::Ak, corner.man}));
    CHECK(corner.man.pressure == 0 && !corner.man.isHurt);
}

TEST("the first of a band is the one the others follow, also when it comes with a wave") {
    Plan plan;
    plan.goal.limit = 20;
    plan.sideBySide = true;
    plan.bands = {{Way::Assault, {}}, {Way::Assault, {}}};
    plan.forces[0] = {planned({500, 1200}, KindId::UaRifle)};
    plan.forces[1] = {planned({500, 1300}, KindId::RuRifle), planned({520, 1300}, KindId::RuRifle)};
    for (PlannedUnit& unit : plan.forces[1]) unit.band = 1;
    Wave wave{1, {planned({400, 1300}, KindId::RuRifle), planned({420, 1300}, KindId::RuRifle)}};
    for (PlannedUnit& unit : wave.units) unit.band = 2;
    plan.waves = {wave};
    Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 3, plan);
    applyOrder(battle, order::End{});
    CHECK(battle.units.size() == 5 && unitAt(battle, 1).follows == unitAt(battle, 1).id && unitAt(battle, 2).follows == unitAt(battle, 1).id);
    CHECK(unitAt(battle, 3).follows == unitAt(battle, 3).id && unitAt(battle, 4).follows == unitAt(battle, 3).id);
}
