#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr int RUNS = 400;

/** A drone 150 m from a soldier in the open, flown by somebody behind it. */
struct Flight {
    Battle battle;
    explicit Flight(KindId drone, int skill = REGULAR) : battle(scene({{0, KindId::UaPilot, openField().x, openField().z}, {1, KindId::RuRocket, openField().x + 170, openField().z}, {0, drone, openField().x + 20, openField().z}})) {
        flyer().pilot = unitAt(battle, 0).id;
        flyer().skill = skill;
    }
    Unit& flyer() { return unitAt(battle, 2); }
    Unit& target() { return unitAt(battle, 1); }
    const Weapon& dive() { return kindOf(flyer()).weapons[0]; }
    double arrival() { return arrivalOf(battle, flyer(), target()); }
};

/** What happened to a drone that dived on its target. */
struct Tally {
    int hit = 0, missed = 0, shotDown = 0, astray = 0;
};
Tally dives(Flight attack) {
    Tally fate;
    for (std::uint32_t seed = 0; seed < RUNS; seed++) {
        Flight played = attack;
        played.battle.rng = seed * 7919;
        Action action;
        shoot(played.battle, played.flyer(), played.dive(), played.target(), 1, Occasion::OwnTurn, action);
        const event::Shot& shot = std::get<event::Shot>(*std::ranges::find_if(action.events, [](const Event& event) { return std::holds_alternative<event::Shot>(event); }));
        const bool isBlast = std::ranges::any_of(action.events, [](const Event& event) { return std::holds_alternative<event::Blast>(event); });
        CHECK(isBlast == !(shot.shotDown || shot.astray));
        (shot.hit ? fate.hit : shot.shotDown ? fate.shotDown : shot.astray ? fate.astray : fate.missed)++;
    }
    return fate;
}

double hits(const Battle& battle, WeaponId id, const Unit& target) { return hitChance(battle, battle.units.front(), weapon(battle.units.front().kind, id), target); }

} // namespace

TEST("the phone game keeps its own numbers, and the PC version has the corrected ones") {
    const UnitKind &phone = kindOf(KindId::Fpv, RuleSet::Phone), &pc = kindOf(KindId::Fpv);
    CHECK(phone.move == 520 && phone.weapons[0].acc == .92 && phone.arrives == 1 && phone.link == Link::None);
    CHECK(pc.move < kindOf(KindId::Ghoul).move * .7 && pc.link == Link::Fibre && kindOf(KindId::Lancet).move < kindOf(KindId::Ghoul).move);
    CHECK(kindOf(KindId::Bohdana).jobs.size() == 5 && kindOf(KindId::Bohdana, RuleSet::Phone).jobs.size() == 4 && kindOf(KindId::Kornet).men == 2);
    CHECK(kindOf(KindId::Bradley).move > kindOf(KindId::Mtlb).move && &kindOf(KindId::Btr).weapons[0] == &kindOf(KindId::Btr, RuleSet::Phone).weapons[0]);
    for (const RuleSet rules : {RuleSet::Phone, RuleSet::Pc}) {
        const Battle battle = newBattle(mapOf(MapId::River), Faction::UA, 5, BattleSize::Full, rules);
        for (const Unit& unit : battle.units) CHECK(&kindOf(unit) == &kindOf(unit.kind, rules) && unit.crew.size() == kindOf(unit).jobs.size());
    }
}

TEST("a drone first has to get there and then has to hit, and most of those that fail never arrive") {
    const Flight attack(KindId::Ghoul);
    Flight asked = attack;
    const double arrival = asked.arrival(), chance = hitChance(asked.battle, asked.flyer(), asked.dive(), asked.target());
    CHECK(chance < arrival && chance > .35 && arrival < .7);
    const Tally fate = dives(attack);
    CHECK(isNear(fate.hit / double(RUNS), chance, .07) && isNear((fate.shotDown + fate.astray) / double(RUNS), 1 - arrival, .07));
}

TEST("whoever fires at it brings it down, and without anybody it loses its way") {
    Flight attack(KindId::Ghoul);
    CHECK(dives(attack).astray == 0);
    attack.target().hasGivenUp = true; // with nobody left who could fire
    CHECK(dives(attack).shotDown == 0);
}

TEST("a good pilot loses fewer drones, and a legend slips past the guns") {
    CHECK(Flight(KindId::Ghoul, ELITE).arrival() > Flight(KindId::Ghoul, CONSCRIPT).arrival() * 1.3);
    Flight legend(KindId::Fpv);
    addUnit(legend.battle, 1, KindId::Gepard, {legend.target().x, legend.target().z + 20});
    const double before = legend.arrival();
    legend.flyer().traits = traitsOf({SoldierTrait::SticksLegend});
    CHECK(legend.arrival() > before * 1.15);
}

TEST("however deep the wood is, some of the drones on a fibre get through") {
    Flight attack(KindId::Fpv);
    attack.target().hasGivenUp = true; // nobody fires at them
    const double before = attack.arrival();
    double worst = before;
    for (double x = 5; x < MW; x += 20) {
        for (double z = 5; z < MH; z += 20) {
            attack.target().x = x;
            attack.target().z = z;
            worst = std::min(worst, attack.arrival());
        }
    }
    CHECK(isNear(worst, before * .4));
}

TEST("a jammer stops radio and not a fibre, and trees stop a fibre and not radio") {
    const auto withJammer = [](KindId kind) {
        Flight attack(kind);
        const double before = attack.arrival();
        addUnit(attack.battle, 0, KindId::Mtlb, {attack.target().x, attack.target().z + 40}).fitted[Upgrade::Jammer] = true;
        return attack.arrival() / before;
    };
    CHECK(withJammer(KindId::Ghoul) < .4 && withJammer(KindId::Fpv) == 1);
    const Map& map = *mapOf(MapId::River);
    Point wood;
    for (int cell = 0; cell < Grid<Ground>::CELLS; cell++) {
        if (map.kinds[cell] == Ground::Woods) wood = cellCentre(cell);
    }
    const auto throughWood = [&](KindId kind) {
        Flight attack(kind);
        for (Unit* unit : {&attack.flyer(), &unitAt(attack.battle, 0)}) unit->x = wood.x, unit->z = wood.z;
        attack.target().x = wood.x + 6;
        attack.target().z = wood.z;
        return attack.arrival();
    };
    CHECK(throughWood(KindId::Fpv) < Flight(KindId::Fpv).arrival() && isNear(throughWood(KindId::Ghoul), Flight(KindId::Ghoul).arrival(), 1e-9));
}

TEST("a shell steered by satellite is of little use once they are jammed, and falls where any other would") {
    Battle battle = scene({{0, KindId::Bohdana, 500, 1300}, {1, KindId::T90, 500, 600}});
    const Weapon& shell = weapon(KindId::Bohdana, WeaponId::Excal);
    battle.plan = Plan{};
    const double before = hits(battle, WeaponId::Excal, unitAt(battle, 1));
    const auto spreadOf = [&](double trust) {
        double sum = 0;
        for (std::uint32_t seed = 0; seed < 100; seed++) {
            Battle played = battle;
            played.plan->satelliteTrust = trust;
            played.rng = seed;
            Action action;
            shoot(played, unitAt(played, 0), shell, Point{500, 600}, 1, Occasion::OwnTurn, action);
            sum += gap(std::get<event::Shot>(action.events[0]).at, {500, 600});
        }
        return sum / 100;
    };
    CHECK(spreadOf(1) < 5 && spreadOf(.06) > 12);
    battle.plan->satelliteTrust = .06;
    CHECK(before > .85 && hits(battle, WeaponId::Excal, unitAt(battle, 1)) < .1);
}

TEST("a shell that follows a laser needs somebody to hold it, and a cheap drone cannot") {
    Battle battle = scene({{0, KindId::Msta, 500, 1300}, {1, KindId::T64, openField().x + 150, openField().z}});
    const Unit& tank = unitAt(battle, 1);
    CHECK(hits(battle, WeaponId::Krasnopol, tank) < .1);
    Unit& drone = addUnit(battle, 0, KindId::Ghoul, {tank.x - 60, tank.z});
    CHECK(hits(battle, WeaponId::Krasnopol, tank) < .1);
    drone.kind = KindId::Zala;
    CHECK(hits(battle, WeaponId::Krasnopol, tank) > .8);
    Battle alone = scene({{0, KindId::Msta, openField().x, openField().z}, {1, KindId::T64, openField().x + 150, openField().z}});
    CHECK(hasLine(alone, unitAt(alone, 0), unitAt(alone, 1)) && hits(alone, WeaponId::Krasnopol, unitAt(alone, 1)) < .1); // the gun itself has no laser
}

TEST("out of a dugout an RPG-7 or an M72 burns everybody inside, and an NLAW nobody") {
    const auto [x, z] = openField();
    for (const auto& [kind, id] : {std::pair{KindId::UaRifle, WeaponId::Law}, std::pair{KindId::RuRocket, WeaponId::Rpg}, std::pair{KindId::UaRocket, WeaponId::Nlaw}}) {
        for (const bool isInside : {true, false}) {
            Battle battle = scene({{0, kind, x, z, 1.5708}, {0, KindId::UaRifle, x, z + 3}, {1, KindId::T90, x + 60, z}});
            if (isInside) battle.works = {{{x, z}, WorkKind::Dugout, 1.5708, 0}};
            const int beside = unitAt(battle, 1).id;
            CHECK(applyOrder(battle, order::Fire{unitAt(battle, 0).id, id, unitAt(battle, 2).id}));
            const Unit* after = findUnit(std::as_const(battle), beside);
            CHECK((!after || after->isHurt) == (isInside && id != WeaponId::Nlaw));
        }
    }
}
