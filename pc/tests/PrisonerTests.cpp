#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

/** One of ours, an enemy 40 m in front of him, and another enemy far away who fights on. */
Battle encounter() {
    const auto [x, z] = openField();
    return scene({{0, KindId::UaRifle, x, z, 1.5708}, {1, KindId::RuRifle, x + 40, z, -1.5708}, {1, KindId::RuRifle, 900, 60}});
}

} // namespace

TEST("whoever has given up is out of the fight, and cannot be aimed at or hurt") {
    Battle battle = encounter();
    Unit &ours = unitAt(battle, 0), &theirs = unitAt(battle, 1);
    const Weapon &rifle = weapon(KindId::UaRifle, WeaponId::Ak), &grenade = weapon(KindId::UaRifle, WeaponId::Frag);
    CHECK(whyNoShot(battle, ours, rifle, theirs) == Refusal::Allowed && knownEnemies(battle, 0).size() == 1);
    Action action;
    giveUp(battle, theirs, action);
    giveUp(battle, theirs, action);
    CHECK(action.events.size() == 1 && std::holds_alternative<event::GaveUp>(action.events[0]));
    CHECK(whyNoShot(battle, ours, rifle, theirs) == Refusal::HasGivenUp && knownEnemies(battle, 0).empty() && !seen(battle, 1, ours));
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        battle.rng = seed;
        explode(battle, grenade, theirs, action);
        injure(battle, theirs, rifle, action);
    }
    CHECK(isOnField(battle, theirs) && !theirs.isHurt);
}

TEST("he lets go of a casualty, his jammer falls silent, and his drone falls") {
    Battle battle = encounter();
    Unit &carrier = unitAt(battle, 0), &pilot = unitAt(battle, 1);
    battle.casualties.push_back({carrier, 99, 2, KindId::UaRifle, "", Severity::Serious, 4, false, false, false, carrier.id});
    carrier.carrying = 99;
    carrier.isJamming = true;
    const int drone = addUnit(battle, 1, KindId::Ghoul, {500, 500}).id;
    findUnit(battle, drone)->pilot = pilot.id;
    Action action;
    giveUp(battle, carrier, action);
    giveUp(battle, pilot, action);
    CHECK(carrier.carrying == 0 && !carrier.isJamming && battle.casualties[0].carrier == 0 && !findUnit(battle, drone));
}

TEST("he does nothing more, and a side of which everybody has given up has lost") {
    Battle battle = encounter();
    Action action;
    giveUp(battle, unitAt(battle, 1), action);
    CHECK(!battle.over);
    applyOrder(battle, order::End{});
    CHECK(battle.side == 1 && active(battle).size() == 1 && !isActive(battle, unitAt(battle, 1)) && whoCovers(battle, 0, unitAt(battle, 0)).empty());
    giveUp(battle, unitAt(battle, 2), action);
    CHECK(battle.over && battle.over->winner == 0 && battle.over->why == Ending::Wiped);
}
