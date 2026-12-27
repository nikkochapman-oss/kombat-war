#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using enum SoldierTrait;

namespace {

/** A leader, a rifleman beside him, one far behind, and an enemy 150 m in front. Everybody of ours is the player's. */
struct Team {
    Battle battle = scene({{0, KindId::UaLeader, openField().x, openField().z}, {0, KindId::UaRifle, openField().x, openField().z + 15}, {0, KindId::UaGunner, openField().x, openField().z + 80}, {1, KindId::RuRifle, openField().x + 150, openField().z}});
    int leader = unitAt(battle, 0).id, near = unitAt(battle, 1).id, far = unitAt(battle, 2).id, enemy = unitAt(battle, 3).id;

    explicit Team(int skill = REGULAR, Traits traits = {}, Traits others = {}) {
        for (const int id : {leader, near, far}) unit(id).uid = id;
        unit(leader).skill = skill;
        unit(leader).traits = traits;
        unit(leader).points = unit(leader).allotted = pointsAt(skill);
        unit(near).traits = unit(far).traits = others;
        enlist(battle);
        guide(battle);
    }
    Unit& unit(int id) { return *findUnit(battle, id); }
    void loseTheLeader() {
        Action action;
        while (findUnit(battle, leader)) injure(battle, unit(leader), weapon(KindId::T90, WeaponId::Hmg), action);
    }
};

constexpr Traits GOOD = traitsOf({SteadyVoice, KnowsHisPeople});

/** The sergeant who is left after the leader has gone down, with the others off the leash. */
struct Leaderless : Team {
    int second = far;
    explicit Leaderless(int skill) : Team(VETERAN, GOOD) {
        unit(second).leads = true;
        unit(second).skill = skill;
        unit(second).points = unit(second).allotted = poolOf(unit(second)); // a machine gunner carries too much for all of them
        loseTheLeader();
    }
};

template <class Sort> int countOf(const std::vector<Event>& events) {
    return static_cast<int>(std::ranges::count_if(events, [](const Event& event) { return std::holds_alternative<Sort>(event); }));
}

} // namespace

TEST("a leader has more authority with rank and with what he is good at, and nobody else has any") {
    Team recruit(CONSCRIPT), regular, good(VETERAN, GOOD);
    CHECK(authorityOf(recruit.unit(recruit.leader)) < authorityOf(regular.unit(regular.leader)) && authorityOf(regular.unit(regular.leader)) < authorityOf(good.unit(good.leader)));
    CHECK(authorityOf(regular.unit(regular.near)) == 0);
}

TEST("near his leader somebody has his flaws in hand, over the radio less, and without him not at all") {
    const Traits flaws = traitsOf({Runner, Reckless});
    Team team(VETERAN, traitsOf({KnowsHisPeople}), flaws);
    const double near = traitFactor(team.unit(team.near), &Effects::exposed), far = traitFactor(team.unit(team.far), &Effects::exposed);
    CHECK(near < far && far < ownFactor(team.unit(team.far), &Effects::exposed) && near < 1.03);
    CHECK(isNear(traitFactor(team.unit(team.near), &Effects::pace), 1.18)); // what a trait gives stays
    team.unit(team.leader).leads = false;
    guide(team.battle);
    CHECK(isNear(traitFactor(team.unit(team.near), &Effects::exposed), 1.2));
}

TEST("with his leader beside him nobody makes a fool of himself when the shooting starts") {
    const Point from = {openField().x + 150, openField().z};
    for (const SoldierTrait trait : {CalmUnderFire, Jumpy, Hothead, Freezes}) {
        Team team(VETERAN, {}, traitsOf({trait}));
        CHECK(instinctOf(team.battle, team.unit(team.near), from) == Instinct::HitTheDeck && instinctOf(team.battle, team.unit(team.far), from) != Instinct::HitTheDeck);
        team.loseTheLeader();
        CHECK(instinctOf(team.battle, team.unit(team.near), from) != Instinct::HitTheDeck);
    }
}

TEST("the right leader corrects a bad first reaction over the radio as well, and leaves a good one alone") {
    const Point from = {openField().x + 150, openField().z};
    Team team(VETERAN, traitsOf({KnowsHisPeople}), traitsOf({Jumpy}));
    Unit& far = team.unit(team.far);
    CHECK(gap(far, team.unit(team.leader)) > 50 && instinctOf(team.battle, far, from) == Instinct::HitTheDeck);
    far.gear[Item::Radio] = false;
    guide(team.battle);
    CHECK(instinctOf(team.battle, far, from) == Instinct::FireWildly);

    Unit& near = team.unit(team.near);
    near.traits = traitsOf({CalmUnderFire});
    CHECK(isInHand(near) && instinctOf(team.battle, near, from) == Instinct::HitTheDeck);
    near.posture = Posture::Prone;
    CHECK(instinctOf(team.battle, near, from) == Instinct::FireBack);
    near.posture = Posture::Stand;
    team.battle.works.push_back({near, WorkKind::Trench, 0, 0});
    CHECK(instinctOf(team.battle, near, from) == Instinct::FireBack);
    near.traits = traitsOf({Jumpy});
    CHECK(instinctOf(team.battle, near, from) == Instinct::HitTheDeck);
}

TEST("each leader helps in his own way") {
    const auto pressed = [](Traits traits) {
        Team team(REGULAR, traits);
        for (const int id : {team.near, team.far}) press(team.unit(id), 40);
        return team;
    };
    Team plain = pressed({}), steady = pressed(traitsOf({SteadyVoice})), front = pressed(traitsOf({LeadsFromTheFront}));
    CHECK(steady.unit(steady.near).pressure < plain.unit(plain.near).pressure && steady.unit(steady.far).pressure < plain.unit(plain.far).pressure);
    for (Team* team : {&plain, &front}) {
        calmDown(team->unit(team->near));
        calmDown(team->unit(team->far));
    }
    CHECK(front.unit(front.near).pressure < plain.unit(plain.near).pressure - 5 && isNear(front.unit(front.far).pressure, plain.unit(plain.far).pressure));
    CHECK(exposureOf(front.unit(front.leader)) > exposureOf(plain.unit(plain.leader)));
    Team fair(REGULAR, traitsOf({HardButFair}));
    CHECK(traitFactor(fair.unit(fair.near), &Effects::grief) < traitFactor(fair.unit(fair.far), &Effects::grief) && traitFactor(fair.unit(fair.far), &Effects::grief) < 1);
}

TEST("a lone wolf is hard to lead, and keeps his head when nobody is there") {
    Team team(VETERAN, traitsOf({KnowsHisPeople}), traitsOf({LoneWolf, Jumpy}));
    CHECK(!isInHand(team.unit(team.near)) && traitFactor(team.unit(team.far), &Effects::shock) < .7 && isNear(traitFactor(team.unit(team.near), &Effects::shock), 1));
}

TEST("when a true leader goes down whoever is beside him goes off the leash, and for a good one nobody does") {
    for (const auto& [skill, traits, turns] : {std::tuple{REGULAR, GOOD, 0}, std::tuple{VETERAN, traitsOf({KnowsHisPeople}), 0}, std::tuple{VETERAN, GOOD, 3}, std::tuple{ELITE, GOOD, 4}}) {
        Team team(skill, traits);
        team.unit(team.near).pressure = 50;
        team.loseTheLeader();
        const Unit &near = team.unit(team.near), &far = team.unit(team.far);
        CHECK(near.wild == turns && far.wild == 0 && isActive(team.battle, far));
        if (turns) CHECK(near.pressure == 0 && !isActive(team.battle, near) && !applyOrder(team.battle, order::Pose{near.id, Posture::Prone}));
        else CHECK(near.pressure >= 50 && isActive(team.battle, near));
    }
}

TEST("a close friend runs for two turns whoever it was, wherever he hears it") {
    Team team(CONSCRIPT);
    team.unit(team.far).friends = {team.leader};
    CHECK(isCloseTo(team.unit(team.far), team.unit(team.leader)) && !isCloseTo(team.unit(team.near), team.unit(team.leader)));
    Team silent = team;
    silent.unit(silent.far).gear[Item::Radio] = false;
    team.loseTheLeader();
    silent.loseTheLeader();
    CHECK(team.unit(team.far).wild == 2 && team.unit(team.near).wild == 0 && silent.unit(silent.far).wild == 0);
}

TEST("whoever has a drone in the air stays with it when his leader goes down") {
    Team team(VETERAN, GOOD);
    Unit& pilot = addUnit(team.battle, 0, KindId::UaPilot, {openField().x, openField().z - 5});
    pilot.uid = pilot.id;
    addUnit(team.battle, 0, KindId::Fpv, openField()).pilot = pilot.id;
    team.loseTheLeader();
    CHECK(isOffTheLeash(team.unit(team.near)) && !isOffTheLeash(pilot));
}

TEST("a lone wolf does not run for his leader, and nobody runs with a friend on his shoulders") {
    for (const bool isLoneWolf : {true, false}) {
        Team team(VETERAN, GOOD, isLoneWolf ? traitsOf({LoneWolf}) : Traits{});
        if (!isLoneWolf) team.unit(team.near).carrying = 99;
        team.loseTheLeader();
        CHECK(!isOffTheLeash(team.unit(team.near)));
    }
}

TEST("no more than two people run at once, friends before anybody else") {
    Team team(VETERAN, GOOD);
    for (const double beside : {5., 10., 25.}) {
        Unit& unit = addUnit(team.battle, 0, KindId::UaRifle, {openField().x, openField().z - beside});
        unit.uid = unit.id;
    }
    Unit& last = team.battle.units.back();
    last.friends = {team.leader};
    team.loseTheLeader();
    CHECK(std::ranges::count_if(team.battle.units, isOffTheLeash) == 2 && last.wild == 3 && unitAt(team.battle, 3).wild == 3);
    Action action;
    lose(team.battle, team.unit(team.near), action);
    CHECK(action.events.empty());
}

TEST("somebody off the leash runs along the line that was shown, and fires") {
    Team team(VETERAN, GOOD);
    team.loseTheLeader();
    const Charge charge = chargeOf(team.battle, team.unit(team.near));
    CHECK(charge.target == team.enemy && charge.path.size() >= 2);
    const std::string before = textOf(team.battle);
    static_cast<void>(chargeOf(team.battle, team.unit(team.near)));
    CHECK(textOf(team.battle) == before);
    const Point end = charge.path.back();
    const std::optional<Outcome> outcome = applyOrder(team.battle, order::End{});
    CHECK(outcome && countOf<event::Shot>(outcome->events) > 0);
    CHECK(gap(team.unit(team.near), end) < 1 && team.unit(team.near).wild == 2 && team.battle.running == 0);
    CHECK(team.battle.orders.size() == 1 && std::holds_alternative<order::End>(team.battle.orders[0]));
}

TEST("he throws his grenade far closer than anybody would") {
    Team team(VETERAN, GOOD);
    team.unit(team.enemy).x = openField().x + 25;
    team.unit(team.enemy).hasBeenShotAt = true;
    team.loseTheLeader();
    const std::optional<Outcome> outcome = applyOrder(team.battle, order::End{});
    bool isClose = false;
    for (const Event& event : outcome->events) {
        const event::Shot* shot = std::get_if<event::Shot>(&event);
        if (shot && shot->weapon == WeaponId::Frag) isClose |= gap(shot->from, shot->at) < weapon(KindId::UaRifle, WeaponId::Frag).blast->light;
    }
    CHECK(isClose);
}

TEST("a leader who acts before him can call him back with his whole turn, a new one only halfway") {
    Leaderless good(VETERAN);
    CHECK(whyNoCallingBack(good.battle, good.unit(good.second), good.unit(good.near)) == Refusal::ActsTooLate);
    std::swap(good.battle.order[1], good.battle.order[2]);
    CHECK(applyOrder(good.battle, order::CallBack{good.second, good.near}));
    CHECK(good.unit(good.second).points == 0 && !isOffTheLeash(good.unit(good.near)) && isActive(good.battle, good.unit(good.near)));

    Leaderless recruit(RESERVIST);
    std::swap(recruit.battle.order[1], recruit.battle.order[2]);
    recruit.unit(recruit.second).points -= 1;
    CHECK(whyNoCallingBack(recruit.battle, recruit.unit(recruit.second), recruit.unit(recruit.near)) == Refusal::NeedsWholeTurn);
    recruit.unit(recruit.second).points += 1;
    const Point before = recruit.unit(recruit.near);
    CHECK(applyOrder(recruit.battle, order::CallBack{recruit.second, recruit.near}));
    applyOrder(recruit.battle, order::End{});
    CHECK(recruit.unit(recruit.near).wild == 1 && gap(recruit.unit(recruit.near), before) < .1);
}

TEST("a leader who had to change his belt at the start of his turn can still call somebody back") {
    Leaderless team(VETERAN);
    std::swap(team.battle.order[1], team.battle.order[2]);
    Unit& second = team.unit(team.second);
    second.loaded[WeaponId::Pk] = 0;
    refresh(second);
    CHECK(second.loaded[WeaponId::Pk] > 0 && second.points < poolOf(second) && whyNoCallingBack(team.battle, second, team.unit(team.near)) == Refusal::Allowed);
}

TEST("a battle in which people run wild ends, and comes to the same from its orders") {
    int runs = 0;
    for (std::uint32_t seed = 1; seed <= 6; seed++) {
        const Battle start = newTestBattle(mapOf(MapId::Village), TestMission::Assault, seed);
        Battle played = start, again = start;
        Action action;
        for (Battle* battle : {&played, &again}) {
            Unit& leader = *std::ranges::find_if(battle->units, [](const Unit& unit) { return unit.leads && isOurs(unit); });
            leader.skill = ELITE;
            lose(*battle, leader, action);
            runs += static_cast<int>(std::ranges::count_if(battle->units, isOffTheLeash));
        }
        playOut(played);
        CHECK(replay(again, played.orders) && textOf(again) == textOf(played));
    }
    CHECK(runs == 6 * 2 * 2);
}
