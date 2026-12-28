// From an operation of the campaign to a battle, and from its end back to the campaign.
#include "DistrictScene.h"
#include "Kombat/District/Battles.h"
#include "Kombat/Kit.h"
#include "Kombat/Leaving.h"
#include "Maps.h"
#include "RealBattle.h"
#include "Testing.h"

using namespace kombat;
using namespace scene;
using enum OperationKind;
using enum PlaceId;

namespace {

Battle battleOf(const BattleOrder& order) { return battleFor(mapOf(placeOf(order.place).map), order); }
Unit& unitOf(Battle& battle, int uid) { return *std::ranges::find(battle.units, uid, &Unit::uid); }

int enemiesIn(const Battle& battle, bool onlyMen = true) {
    const auto isMeant = [&](const PlannedUnit& unit) { return (kindOf(unit.kind).men == 1) == onlyMen && !unit.isTarget; };
    auto count = std::ranges::count_if(battle.plan->forces[1], isMeant);
    for (const Wave& wave : battle.plan->waves) count += std::ranges::count_if(wave.units, isMeant);
    return static_cast<int>(count);
}

/** The battle ends like this, wherever it is. */
void finish(Battle& battle, int winner, Ending why) { battle.over = {winner, why}; }

const Fared* find(const BattleResult& result, int id) {
    const auto fared = std::ranges::find(result.people, id, &Fared::id);
    return fared == result.people.end() ? nullptr : &*fared;
}

void goDown(Battle& battle, int uid, Severity severity) {
    const Unit unit = unitOf(battle, uid);
    battle.units.remove_if([&](const Unit& other) { return other.uid == uid; });
    battle.casualties.push_back({unit, unit.id, uid, unit.kind, "", severity});
}

} // namespace

// ── Going in ──

TEST("everybody goes into battle as himself: his job, his rank, his traits, his friends, and the first one leads") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    order.people[1].speciality = Speciality::Drones;
    order.people[1].xp = 30;
    order.people[1].traits = {TraitName::Ox, TraitName::Scrounger}; // the battle knows only one of them
    order.bonds = {{std::min(order.people[1].id, order.people[2].id), std::max(order.people[1].id, order.people[2].id), Tie::Trusts}, {std::min(order.people[1].id, order.people[3].id), std::max(order.people[1].id, order.people[3].id), Tie::DoesNotGetOn}};
    Battle battle = battleOf(order);
    const Unit& pilot = unitOf(battle, 2);
    CHECK(pilot.kind == KindId::UaPilot && pilot.skill == ELITE && pilot.crew[0] == order.people[1].name && traitsIn(pilot.traits) == std::vector{SoldierTrait::Ox});
    CHECK(pilot.friends == std::vector{3} && unitOf(battle, 3).friends == std::vector{2} && pilot.grudges == std::vector{4} && unitOf(battle, 4).grudges == std::vector{2});
    for (int uid = 1; uid <= static_cast<int>(order.people.size()); uid++) CHECK(unitOf(battle, uid).leads == (uid == 1));
}

TEST("whoever is tired walks less far and aims worse, and good spirits help") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    order.people[1].tiredness = 90;
    order.people[2].tiredness = order.people[3].tiredness = 0;
    order.people[2].morale = 90;
    order.people[3].morale = 20;
    Battle battle = battleOf(order);
    CHECK(unitOf(battle, 2).boost.move < unitOf(battle, 3).boost.move && unitOf(battle, 2).boost.aim < unitOf(battle, 3).boost.aim);
    CHECK(unitOf(battle, 4).boost.aim < unitOf(battle, 3).boost.aim);
}

TEST("they carry what is in the store, and no more than that") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    order.people[1].speciality = Speciality::Rockets;
    order.people[2].speciality = Speciality::Drones;
    order.stores = {};
    Battle empty = battleOf(order);
    CHECK(!unitOf(empty, 2).ammo[WeaponId::Nlaw] && !unitOf(empty, 2).ammo[WeaponId::Rpg] && !unitOf(empty, 3).drones);
    const int few = unitOf(empty, 2).ammo[WeaponId::Ak];
    order.stores[Supply::Ammunition] = order.stores[Supply::Rpg7] = 5;
    order.stores[Supply::HomeMadeFpv] = 3;
    order.stores[Supply::FibreFpv] = 1;
    Battle battle = battleOf(order);
    CHECK(unitOf(battle, 2).ammo[WeaponId::Rpg] == 2 && weaponOf(unitOf(battle, 2), WeaponId::Rpg) && unitOf(battle, 2).ammo[WeaponId::Ak] > few);
    CHECK(unitOf(battle, 3).drones == 1 && unitOf(battle, 3).flies == KindId::Fpv); // the best first
    order.stores[Supply::FibreFpv] = 0;
    order.weather = Weather::RainAndWind; // the weather is the battle's business, and forbids nothing
    Battle wet = battleOf(order);
    CHECK(unitOf(wet, 3).drones == 3 && unitOf(wet, 3).flies == KindId::UaRadioFpv);
    order.stores[Supply::Javelin] = 1;
    Battle armed = battleOf(order);
    CHECK(unitOf(armed, 2).ammo[WeaponId::Nlaw] == 1 && !unitOf(armed, 2).ammo[WeaponId::Rpg]);
}

TEST("the radio operator takes the jammer along, if there is one") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    for (std::size_t i = 1; i < order.people.size(); i++) order.people[i].speciality = Speciality::Radio;
    order.stores[Supply::Jammer] = 1;
    const Battle battle = battleOf(order);
    CHECK(std::ranges::count_if(battle.units, [](const Unit& unit) { return unit.gear[Item::Jammer]; }) == 1);
}

TEST("the 60 mm mortar comes to where we hold a place, for two people, and stays at home otherwise") {
    for (const OperationKind kind : {Hold, Raid}) {
        BattleOrder order = orderFor(kind, HirkaKrynytsia);
        for (std::size_t i = 1; i < order.people.size(); i++) order.people[i].speciality = Speciality::Rifle;
        order.stores[Supply::Mortar60] = 1;
        order.stores[Supply::Mortar60Rounds] = 6;
        const Battle battle = battleOf(order);
        CHECK(std::ranges::count_if(battle.units, [](const Unit& unit) { return std::ranges::find(unit.extras, WeaponId::Mortar60) != unit.extras.end(); }) == (kind == Hold));
        CHECK(std::ranges::count_if(battle.units, [](const Unit& unit) { return unit.ammo[WeaponId::Mortar60] == 3; }) == (kind == Hold ? 2 : 0));
    }
}

TEST("what the commander is best at shows in the battle") {
    BattleOrder order = orderFor(Hold, HirkaKrynytsia);
    order.people[1].speciality = Speciality::Drones;
    order.stores[Supply::FibreFpv] = 9;
    order.fireSupport = FireSupport{Guns::Mortars82, 2};
    Battle plain = battleOf(order);
    const auto with = [&](School school) {
        order.school = school;
        return battleOf(order);
    };
    Battle manoeuvre = with(School::Manoeuvre), assault = with(School::Assault), drones = with(School::Drones), logistics = with(School::Logistics);
    CHECK(unitOf(manoeuvre, 1).boost.move > unitOf(plain, 1).boost.move && unitOf(assault, 1).boost.aim > unitOf(plain, 1).boost.aim);
    CHECK(unitOf(drones, 2).drones == unitOf(plain, 2).drones + 1 && unitOf(logistics, 1).ammo[WeaponId::Ak] == unitOf(plain, 1).ammo[WeaponId::Ak] + 1);
    CHECK(plain.support.size() == 1 && plain.support[0].battery == BatteryId::Mortars82 && plain.support[0].missions == 2);
    CHECK(with(School::Fires).support[0].missions == 3 && with(School::Fires).support[0].skill > plain.support[0].skill);
}

TEST("in the dark everybody sees less far, and a team that owns the night more than others") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    const auto sightsOf = [&] {
        Battle battle = battleOf(order);
        return std::pair(sightOf(unitOf(battle, 1)), sightOf(*std::ranges::find(battle.units, 1, &Unit::side)));
    };
    const auto [ourDay, theirDay] = sightsOf();
    order.isNight = true;
    const auto [ourNight, theirNight] = sightsOf();
    order.teamTraits = {TeamTrait::OwnsTheNight};
    CHECK(theirNight < ourNight && ourNight < ourDay && theirNight < theirDay && sightsOf().first > ourNight);
}

TEST("the day's weather and mud come into the battle once: by its own rules, and not in what people can do as well") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    const Battle clear = battleOf(order);
    order.weather = Weather::Fog;
    order.isMuddy = true;
    const Battle foggy = battleOf(order);
    CHECK(foggy.conditions.weather == Weather::Fog && foggy.conditions.isMuddy && clear.conditions.weather == Weather::Clear && !clear.conditions.isMuddy);
    CHECK(std::ranges::equal(clear.units, foggy.units, [](const Unit& a, const Unit& b) { return a.boost.sight == b.boost.sight && a.boost.move == b.boost.move; }));
}

TEST("vehicles drive slowly on a field as small as this") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia, {.soldiers = 9, .vehicles = 1});
    order.vehicle = Vehicle{3, KindId::T64, 100};
    const Battle battle = battleOf(order);
    CHECK(std::ranges::find(battle.units, KindId::T64, &Unit::kind)->boost.move < .5);
    CHECK(std::ranges::any_of(battle.plan->waves, [](const Wave& wave) { return wave.units.front().kind == KindId::Btr && wave.units.front().boost.move < .5; }));
}

TEST("a driver has learned the wheel and the gun, and so has whoever has done his job before") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    for (auto& person : order.people) person.speciality = Speciality::Rifle;
    order.people[1].speciality = Speciality::Driver;
    order.people[2].practice[Speciality::Driver] = 1;
    Battle battle = battleOf(order);
    for (int uid = 1; uid <= 4; uid++) CHECK(unitOf(battle, uid).drives == (uid == 2 || uid == 3) && unitOf(battle, uid).guns == unitOf(battle, uid).drives);
}

TEST("where his guards expect nobody the first of his vehicles stands empty, and the next one comes with the others") {
    const auto battleWith = [](int vehicles, bool hasGuns) { return battleOf(orderFor(Raid, HirkaKrynytsia, {.soldiers = 9, .vehicles = vehicles, .hasGuns = hasGuns})); };
    const auto comeIn = [](const Battle& battle) { return std::ranges::count_if(battle.plan->waves, [](const Wave& wave) { return kindOf(wave.units.front().kind).men != 1; }); };
    const Battle one = battleWith(1, true), two = battleWith(2, true), target = battleWith(1, false);
    CHECK(one.plan->parked.size() == 1 && comeIn(one) == 0 && two.plan->parked.size() == 1 && comeIn(two) == 1);
    CHECK(target.plan->parked.empty()); // it is what they have come for
    const auto parked = std::ranges::find_if(one.units, &Unit::isParked);
    CHECK(parked->kind == KindId::Btr && gap(*parked, one.goal) < 80 && parked->z < one.goal.z); // behind them, as seen from us
}

TEST("a team brings what it has learned together") {
    BattleOrder order = orderFor(Raid, HirkaKrynytsia);
    order.people[1].speciality = Speciality::Rifle;
    Battle plain = battleOf(order);
    const auto with = [&](TeamTrait trait) {
        order.teamTraits = {trait};
        return battleOf(order);
    };
    Battle ghosts = with(TeamTrait::Ghosts), worn = with(TeamTrait::WornThin), hunters = with(TeamTrait::DroneHunters);
    CHECK(unitOf(ghosts, 1).boost.exposed < unitOf(plain, 1).boost.exposed && unitOf(worn, 1).boost.aim < unitOf(plain, 1).boost.aim);
    CHECK(std::ranges::count_if(hunters.units, [](const Unit& unit) { return unit.ammo[WeaponId::Shotgun] > 0; }) == 1);
    order.kind = Hold;
    Battle holders = with(TeamTrait::BridgeHolders), others = with(TeamTrait::Ghosts);
    CHECK(unitOf(holders, 1).boost.exposed < unitOf(others, 1).boost.exposed); // nobody is a ghost where he is expected
}

TEST("the enemy has the people, the rank, the trenches and the vehicles that stand there") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia, {.soldiers = 9, .skill = REGULAR, .vehicles = 1, .dug = 50});
    Battle battle = battleOf(order);
    CHECK(enemiesIn(battle) == 9 && enemiesIn(battle, false) == 1);
    CHECK(std::ranges::all_of(battle.units, [&](const Unit& unit) { return unit.side == 0 || workAt(battle, unit)->kind == WorkKind::Trench; }));
    order.enemy.soldiers = 14;
    order.enemy.vehicles = 0;
    CHECK(enemiesIn(battleOf(order)) == 14 && enemiesIn(battleOf(order), false) == 0);
    order.enemy.skill = SEASONED;
    CHECK(battleOf(order).plan->breaksAt > battle.plan->breaksAt);
}

TEST("not all of a big attack comes to where we are, but a bigger one is still a harder one") {
    BattleOrder order = orderFor(Hold, RachyiBrid, {.soldiers = 26});
    const int some = enemiesIn(battleOf(order));
    order.enemy.soldiers = 50;
    CHECK(some < 26 && enemiesIn(battleOf(order)) > some && enemiesIn(battleOf(order)) < 50);
    order.phase = Phase::Armour;
    CHECK(enemiesIn(battleOf(order)) > some + 5);
}

TEST("how he attacks depends on the phase of the war, and good troops slip past when they are few") {
    const auto comesBy = [](Phase phase, int skill, Way way) {
        BattleOrder order = orderFor(Hold, RachyiBrid, {.soldiers = 16, .skill = skill, .vehicles = 1});
        order.phase = phase;
        return std::ranges::any_of(battleOf(order).plan->bands, [&](const Band& band) { return band.way == way; });
    };
    CHECK(comesBy(Phase::Armour, REGULAR, Way::Column) && !comesBy(Phase::Drones, REGULAR, Way::Column) && comesBy(Phase::Drones, REGULAR, Way::Probe));
    CHECK(comesBy(Phase::SmallGroups, REGULAR, Way::Infiltrate) && !comesBy(Phase::SmallGroups, CONSCRIPT, Way::Infiltrate) && !comesBy(Phase::Drones, REGULAR, Way::Infiltrate));
}

TEST("whoever attacks is driven on for longer than whoever is stormed, and his waves follow each other closely if he has seen through us") {
    BattleOrder order = orderFor(Hold, RachyiBrid, {.soldiers = 26});
    order.phase = Phase::Armour;
    const auto lastOf = [](const Battle& battle) { return std::ranges::max(battle.plan->waves, {}, &Wave::round).round; };
    const Battle attack = battleOf(order);
    order.isExpected = true;
    CHECK(lastOf(battleOf(order)) < lastOf(attack));
    order.kind = Assault;
    CHECK(battleOf(order).plan->breaksAt < attack.plan->breaksAt);
}

TEST("his drones come with pilots who can be found, whatever the weather") {
    const auto dronesIn = [](const Battle& battle) {
        int count = 0;
        for (const Wave& wave : battle.plan->waves) {
            for (const PlannedUnit& unit : wave.units) count += unit.kit && unit.kit->drones ? unit.kit->drones->count : 0;
        }
        return count;
    };
    BattleOrder order = orderFor(Hold, RachyiBrid, {.soldiers = 12, .drones = 2});
    CHECK(dronesIn(battleOf(order)) == 2);
    order.weather = Weather::Snow;
    CHECK(dronesIn(battleOf(order)) == 2);
}

TEST("an enemy who has seen through us is awake, and his help is nearer") {
    BattleOrder order = orderFor(Raid, HirkaKrynytsia, {.soldiers = 12, .hasGuns = true});
    const Battle quiet = battleOf(order);
    order.isExpected = true;
    const Battle ready = battleOf(order);
    const auto isUnaware = [](const Battle& battle) { return std::ranges::any_of(battle.units, [](const Unit& unit) { return unit.side == 1 && isSoldier(unit) && unit.holdsFire; }); };
    CHECK(isUnaware(quiet) && !isUnaware(ready) && ready.plan->waves.front().round < quiet.plan->waves.front().round);
    const auto guard = std::ranges::find_if(quiet.units, [](const Unit& unit) { return unit.side == 1 && isSoldier(unit); });
    CHECK(guard->skill < quiet.plan->waves.front().units.front().skill); // the best of them do not stand guard
}

TEST("a raid finds the most dangerous thing he has there, or the carrier that brings his supplies") {
    const auto targetOf = [](const Force& force) {
        const Battle battle = battleOf(orderFor(Raid, HirkaKrynytsia, force));
        return std::ranges::find_if(battle.units, &Unit::isTarget)->kind;
    };
    CHECK(targetOf({.soldiers = 9, .vehicles = 1, .drones = 2, .hasGuns = true}) == KindId::Msta && targetOf({.soldiers = 9, .vehicles = 1, .drones = 2}) == KindId::RuRifle);
    CHECK(targetOf({.soldiers = 9, .vehicles = 1}) == KindId::Btr && targetOf({.soldiers = 9}) == KindId::Mtlb);
}

TEST("behind his lines there are only scrapes, a howitzer lies under a net, and pilots who are raided do not come a second time") {
    const Battle guns = battleOf(orderFor(Raid, HirkaKrynytsia, {.soldiers = 9, .hasGuns = true, .dug = 100}));
    CHECK(!guns.works.empty() && std::ranges::all_of(guns.works, [](const Work& work) { return work.kind == WorkKind::Scrape; }));
    CHECK(std::ranges::find_if(guns.units, &Unit::isTarget)->fitted[Upgrade::Netting]);
    const auto pilotsIn = [](const Force& force) {
        const Battle battle = battleOf(orderFor(Raid, HirkaKrynytsia, force));
        return std::ranges::count_if(battle.plan->waves, [](const Wave& wave) { return wave.units.front().kit && wave.units.front().kit->drones; });
    };
    CHECK(pilotsIn({.soldiers = 9, .drones = 2, .hasGuns = true}) == 1 && pilotsIn({.soldiers = 9, .drones = 2}) == 0);
}

TEST("nobody sits in the vehicle that a raid is for: it neither fires nor looks out") {
    Battle battle = battleOf(orderFor(Raid, HirkaKrynytsia, {.soldiers = 9, .vehicles = 1}));
    const Unit& carrier = *std::ranges::find_if(battle.units, &Unit::isTarget);
    Unit& near = unitOf(battle, 1);
    static_cast<Point&>(near) = {carrier.x, carrier.z + 12};
    for (const Weapon* weapon : weaponsOf(carrier)) CHECK(whyNoWeapon(carrier, *weapon) != Refusal::Allowed);
    CHECK(!spotsFrom(battle, carrier, carrier, near) && spotsFrom(battle, near, near, carrier));
}

TEST("our own trenches, brigade's soldiers, a vehicle and a reporter are there too") {
    BattleOrder order = orderFor(Hold, RachyiBrid);
    order.works = Works::Trench;
    order.allies = 5;
    order.vehicle = Vehicle{3, KindId::T64, 60};
    order.reporter = Closeness::Front;
    Battle battle = battleOf(order);
    CHECK(std::ranges::all_of(battle.units, [&](const Unit& unit) { return !isOurs(unit) || workAt(battle, unit); }));
    const auto count = [&](auto isMeant) { return std::ranges::count_if(battle.units, isMeant); };
    CHECK(count([](const Unit& unit) { return unit.isAllied && isSoldier(unit) && !unit.isUnarmed; }) == 5 && count(&Unit::isUnarmed) == 1);
    CHECK(count([](const Unit& unit) { return unit.isAllied && unit.kind == KindId::UaRocket; }) == 1);
    const auto tank = std::ranges::find(battle.units, KindId::T64, &Unit::kind);
    CHECK(tank != battle.units.end() && std::abs(tank->hp / kindOf(*tank).hp - .6) < .01 && isManned(*tank, Station::Drive));
}

TEST("the one we look for lies between us and the enemy, and nobody has to find a man who is not there") {
    BattleOrder order = orderFor(Rescue, HirkaKrynytsia);
    CHECK(battleOf(order).casualties.size() == 1 && battleOf(order).casualties[0].kind == KindId::UaPilot); // a drone crew of brigade
    order.sought = {{40, "Somebody We Know", true}, {41, "Another One", false}};
    const Battle battle = battleOf(order);
    CHECK(battle.casualties.size() == 2 && battle.casualties[0].name == "Somebody We Know" && battle.casualties[0].severity == Severity::Serious && battle.casualties[0].isStable);
    CHECK(battle.casualties[1].severity == Severity::Deadly && gap(battle.casualties[0], battle.casualties[1]) < 20 && gap(battle.casualties[0], battle.casualties[1]) > 2);
    BattleOrder hunt = orderFor(KillOrCapture, HirkaKrynytsia);
    const auto hasTarget = [&] {
        const Battle night = battleOf(hunt);
        return std::ranges::any_of(night.units, &Unit::isTarget);
    };
    CHECK(hasTarget());
    hunt.isTargetThere = false;
    CHECK(!hasTarget() && battleOf(hunt).plan->errand == Errand::Search);
}

TEST("a snatch and a break out have no battle yet") {
    CHECK(!canBeFought(Snatch) && !canBeFought(BreakOut));
    for (const OperationKind kind : {Hold, Assault, Raid, Rescue, Reconnaissance, KillOrCapture}) CHECK(canBeFought(kind));
}

// ── Coming back ──

TEST("the dead, the wounded, those left behind and whoever saved them come back by name") {
    const BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    const auto idOf = [&](int uid) { return order.people[static_cast<std::size_t>(uid - 1)].id; };
    for (const bool isWon : {true, false}) {
        Battle battle = battleOf(order);
        goDown(battle, 2, Severity::Serious);
        battle.shared = {{Shared::Treated, 6, 2}, {Shared::BroughtIn, 3, 2}};
        goDown(battle, 4, Severity::Deadly);
        unitOf(battle, 5).isHurt = true;
        finish(battle, isWon ? 0 : 1, isWon ? Ending::Broken : Ending::Retreat);
        const BattleResult result = resultOf(battle, order);
        CHECK(result.isWon == isWon && result.isWithdrawn != isWon && result.people.size() == 3);
        CHECK(find(result, idOf(2))->fate == (isWon ? Fate::SeriousWound : Fate::Missing));
        CHECK(find(result, idOf(2))->savedBy == (isWon ? std::optional(idOf(3)) : std::nullopt)); // nobody has got him home
        CHECK(find(result, idOf(4))->fate == Fate::Dead && find(result, idOf(4))->isBroughtOut == isWon && find(result, idOf(5))->fate == Fate::LightWound);
    }
}

TEST("whoever was left behind bleeding may live or not, and whoever had been treated lives") {
    const BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    for (const bool isTreated : {true, false}) {
        Battle battle = battleOf(order);
        goDown(battle, 2, Severity::Serious);
        battle.casualties[0].isStable = isTreated;
        battle.units.remove_if([](const Unit& unit) { return unit.side == 0; }); // nobody can bring him home
        finish(battle, 1, Ending::Wiped);
        int alive = 0;
        for (battle.rng = 1; battle.rng <= 100; battle.rng++) alive += find(resultOf(battle, order), order.people[1].id)->isAlive;
        CHECK(isTreated ? alive == 100 : alive > 20 && alive < 80);
    }
}

TEST("whoever was pinned for long was overwhelmed") {
    const BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    Battle battle = battleOf(order);
    battle.service[1].roundsPinned = 2;
    finish(battle, 0, Ending::Broken);
    CHECK(resultOf(battle, order).people.size() == 1 && resultOf(battle, order).people[0].wasOverwhelmed);
}

TEST("what the enemy and brigade have lost is counted, but nobody who had not come yet") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia, {.soldiers = 12, .vehicles = 1, .drones = 2});
    order.allies = 4;
    Battle battle = battleOf(order);
    const auto removeOne = [&](auto isMeant) { battle.units.erase(std::ranges::find_if(battle.units, isMeant)); };
    for (int i = 0; i < 2; i++) removeOne([](const Unit& unit) { return unit.side == 1; });
    removeOne([](const Unit& unit) { return unit.isAllied; });
    finish(battle, 0, Ending::Goal);
    const BattleResult result = resultOf(battle, order);
    CHECK(result.soldiersLost == 2 && result.alliesLost == 1 && result.vehiclesLost == 0 && result.dronesLost == 0);
    battle.turn = 30; // everybody has come, and nobody of those is left
    CHECK(resultOf(battle, order).vehiclesLost == 1 && resultOf(battle, order).dronesLost == 2 && resultOf(battle, order).soldiersLost == 9);
}

TEST("what they have fired is gone from the store, also with somebody who does not come back") {
    BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    order.people[1].speciality = Speciality::Rockets;
    order.people[2].speciality = Speciality::Drones;
    order.stores[Supply::Rpg7] = 3;
    order.stores[Supply::Javelin] = order.stores[Supply::FibreFpv] = 0;
    order.stores[Supply::RadioFpv] = 4;
    Battle battle = battleOf(order);
    unitOf(battle, 3).drones = 1;
    finish(battle, 0, Ending::Broken);
    CHECK(resultOf(battle, order).used[Supply::RadioFpv] == 3 && resultOf(battle, order).used[Supply::Rpg7] == 0 && resultOf(battle, order).used[Supply::Ammunition] == 0);
    unitOf(battle, 1).ammo[WeaponId::Ak] -= 2;
    goDown(battle, 2, Severity::Deadly);
    const BattleResult result = resultOf(battle, order);
    CHECK(result.used[Supply::Rpg7] == 2 && result.used[Supply::Ammunition] == 1);
}

TEST("a place that brigade wanted held for a time counts as given up in time, and otherwise it has to be held") {
    for (const HoldOrder wanted : {HoldOrder::ThenLeave, HoldOrder::AtAnyCost}) {
        BattleOrder order = orderFor(Hold, RachyiBrid);
        order.order = wanted;
        Battle battle = battleOf(order);
        CHECK((battle.plan->leaveFrom > 0) == (wanted == HoldOrder::ThenLeave));
        battle.turn = std::max(1, battle.plan->leaveFrom);
        finish(battle, mayLeave(battle) ? 0 : 1, mayLeave(battle) ? Ending::Away : Ending::Retreat);
        const BattleResult result = resultOf(battle, order);
        CHECK(!result.isWon && result.isWithdrawn && (result.done == 100) == (wanted == HoldOrder::ThenLeave));
    }
}

TEST("how much was done by the time they broke off: of the time if brigade had set one, of the enemy otherwise, and in a raid nothing") {
    BattleOrder order = orderFor(Hold, RachyiBrid);
    order.order = HoldOrder::ThenLeave;
    const auto doneIn = [&](OperationKind kind) {
        order.kind = kind;
        Battle battle = battleOf(order);
        battle.turn = 5;
        for (int i = 0; i < 2 && kind != Hold; i++) battle.units.erase(std::ranges::find_if(battle.units, [](const Unit& unit) { return unit.side == 1 && !unit.isTarget; }));
        finish(battle, 1, Ending::Retreat);
        return resultOf(battle, order).done;
    };
    CHECK(doneIn(Hold) == 50 && doneIn(Assault) > 0 && doneIn(Assault) < 60 && doneIn(Raid) == 0);
}

TEST("a rescue is done when he is out, and the hunt for a man when he is dead") {
    BattleOrder order = orderFor(Rescue, HirkaKrynytsia);
    order.sought = {{40, "Somebody We Know", true}};
    Battle battle = battleOf(order);
    finish(battle, 0, Ending::Away);
    battle.errandRounds = 1;
    CHECK(!resultOf(battle, order).isWon && !find(resultOf(battle, order), 40)); // they got to him and left him there
    battle.casualties[0].isSafe = true;
    CHECK(resultOf(battle, order).isWon && find(resultOf(battle, order), 40)->fate == Fate::SeriousWound);
    battle.casualties[0].isSafe = false;
    battle.errandRounds = 0;
    finish(battle, 0, Ending::Wiped); // nobody was with him yet, but nobody is left to keep them from him
    CHECK(resultOf(battle, order).isWon && find(resultOf(battle, order), 40)->fate == Fate::SeriousWound);
    battle.casualties[0].severity = Severity::Deadly;
    battle.errandRounds = 1;
    finish(battle, 0, Ending::Away);
    CHECK(find(resultOf(battle, order), 40)->fate == Fate::Dead && find(resultOf(battle, order), 40)->isBroughtOut); // they have brought him with them

    for (const bool isThere : {true, false}) {
        BattleOrder hunt = orderFor(KillOrCapture, HirkaKrynytsia);
        hunt.isTargetThere = isThere;
        Battle night = battleOf(hunt);
        finish(night, 1, Ending::Retreat);
        CHECK(!resultOf(night, hunt).isWon && resultOf(night, hunt).target == (isThere ? TargetFate::GotAway : TargetFate::NotThere));
        night.units.remove_if([](const Unit& unit) { return unit.isTarget; });
        night.errandRounds = 1;
        finish(night, 0, Ending::Away);
        CHECK(resultOf(night, hunt).isWon == isThere && resultOf(night, hunt).target == (isThere ? TargetFate::Killed : TargetFate::NotThere));
    }
}

TEST("whether they were noticed, the reporter was hit, and what became of the vehicle") {
    BattleOrder order = orderFor(Raid, HirkaKrynytsia);
    order.reporter = Closeness::Front;
    order.vehicle = Vehicle{3, KindId::Btr, 80};
    Battle battle = battleOf(order);
    finish(battle, 0, Ending::Away);
    BattleResult result = resultOf(battle, order);
    CHECK(result.wasUnseen && !result.isReporterHurt && result.vehicleCondition == 80);
    battle.isNoticed = true;
    battle.units.remove_if([](const Unit& unit) { return unit.isAllied; });
    result = resultOf(battle, order);
    CHECK(!result.wasUnseen && result.isReporterHurt && result.vehicleCondition == 0 && result.alliesLost == 0);
}

TEST("whoever has given up is a prisoner if the field is ours or one of ours has him, and otherwise he goes home") {
    const BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    Battle battle = battleOf(order);
    Unit& man = *std::ranges::find(battle.units, 1, &Unit::side);
    man.hasGivenUp = true;
    finish(battle, 0, Ending::Broken);
    CHECK(resultOf(battle, order).prisoners.size() == 1 && resultOf(battle, order).soldiersLost == 1);
    for (const PrisonerNature nature : {PrisonerNature::Silent, PrisonerNature::Liar}) { // he stays the man who was seen to give up
        man.nature = nature;
        CHECK(resultOf(battle, order).prisoners.front().nature == nature);
    }
    finish(battle, 1, Ending::Retreat);
    CHECK(resultOf(battle, order).prisoners.empty() && resultOf(battle, order).soldiersLost == 0);
    unitOf(battle, 2).prisoners = {man.id};
    CHECK(resultOf(battle, order).prisoners.size() == 1 && resultOf(battle, order).soldiersLost == 1);
}

TEST("the important man can be brought back alive, and then he is an officer who knows a lot") {
    const BattleOrder order = orderFor(KillOrCapture, HirkaKrynytsia);
    Battle battle = battleOf(order);
    Unit& man = *std::ranges::find_if(battle.units, &Unit::isTarget);
    man.hasGivenUp = true;
    CHECK(!mayLeave(battle)); // he has given up, but nobody has him
    unitOf(battle, 2).prisoners = {man.id};
    CHECK(mayLeave(battle));
    finish(battle, 0, Ending::Away);
    const BattleResult result = resultOf(battle, order);
    CHECK(result.isWon && result.target == TargetFate::Captured && result.prisoners.size() == 1 && result.prisoners[0].rank == PrisonerRank::Officer && result.prisoners[0].role == PrisonerRole::Staff);
}

TEST("a vehicle of his is ours if it was driven off the map or the field is ours, and lost to him if it is gone in any other way") {
    const BattleOrder order = orderFor(Raid, HirkaKrynytsia, {.soldiers = 9, .vehicles = 1, .hasGuns = true});
    Battle battle = battleOf(order);
    finish(battle, 0, Ending::Away);
    CHECK(resultOf(battle, order).taken.empty() && resultOf(battle, order).vehiclesLost == 0);
    Unit& carrier = *std::ranges::find_if(battle.units, &Unit::isParked);
    Battle held = battle;
    finish(held, 0, Ending::Wiped);
    CHECK(resultOf(held, order).taken.size() == 1 && resultOf(held, order).vehiclesLost == 1);
    Battle burnt = battle;
    burnt.units.remove_if([](const Unit& unit) { return unit.isParked; });
    CHECK(resultOf(burnt, order).taken.empty() && resultOf(burnt, order).vehiclesLost == 1);

    static_cast<Point&>(unitOf(battle, 1)) = {carrier.x + kindOf(carrier).size + 2, carrier.z};
    battle.over.reset();
    CHECK(applyOrder(battle, order::GetIn{unitOf(battle, 1).id, carrier.id, 0}));
    carrier.hp = kindOf(carrier).hp / 2;
    finish(battle, 1, Ending::Wiped);
    CHECK(resultOf(battle, order).taken.empty() && resultOf(battle, order).vehiclesLost == 0); // it stays where it was hit
    battle.away.splice(battle.away.end(), battle.units, std::ranges::find_if(battle.units, &Unit::isTaken));
    finish(battle, 0, Ending::Away);
    const BattleResult result = resultOf(battle, order);
    CHECK(result.taken.size() == 1 && result.taken[0].kind == KindId::Btr && result.taken[0].condition == 50 && result.vehiclesLost == 1);
    CHECK(result.used[Supply::M72] == 0 && find(result, order.people[0].id) == nullptr); // whoever sits in it is not lost, nor is what he carries
}

TEST("what they did for each other, or nearly to each other, is told") {
    const BattleOrder order = orderFor(Assault, HirkaKrynytsia);
    Battle battle = battleOf(order);
    battle.shared = {{Shared::Covered, 1, 2}, {Shared::NearlyHit, 3, 4}, {Shared::Treated, 5, 6}};
    finish(battle, 0, Ending::Broken);
    const std::vector<Incident> incidents = resultOf(battle, order).incidents;
    CHECK(incidents.size() == 2 && incidents[0].by == order.people[0].id && incidents[0].to == order.people[1].id && incidents[0].isGood && incidents[1].by == order.people[2].id && !incidents[1].isGood);
}

// ── In the campaign ──

TEST("brigade's soldiers next door storm a place with us, and are missing there if they fall") {
    for (const auto& [there, come] : {std::pair{5, 5}, std::pair{20, 6}, std::pair{1, 4}}) { // brigade sends whoever is short
        Campaign campaign = quietCampaign();
        campaign.picture.garrisons[RachyiBrid].allies = there;
        CHECK(begin(campaign, {.kind = Assault, .target = HirkaKrynytsia}) && battleOrderOf(campaign)->allies == come);
        CHECK(settle(campaign, {.alliesLost = 2}) && campaign.picture.garrisons[RachyiBrid].allies == std::max(0, there - 2));
    }
}

TEST("in the last operation brigade gives all it has") {
    Campaign campaign = quietCampaign();
    campaign.picture.garrisons[RachyiBrid].allies = 0;
    const Operation last{.kind = Assault, .target = HirkaKrynytsia, .isLast = true};
    campaign.picture.last = last;
    CHECK(begin(campaign, last) && battleOrderOf(campaign)->allies >= 6);
}

TEST("a real battle goes the same way again, and its result is taken in by the campaign") {
    for (const OperationKind kind : {Assault, Raid, Reconnaissance}) {
        Campaign campaign = quietCampaign();
        CHECK(begin(campaign, {.kind = kind, .target = HirkaKrynytsia}));
        const BattleOrder order = *battleOrderOf(campaign);
        const Battle first = fightItOut(order), second = fightItOut(order);
        CHECK(first.over && first.turn == second.turn && first.rng == second.rng);
        CHECK(settle(campaign, resultOf(first, order)) && campaign.picture.diary.size() == 1);
    }
}
