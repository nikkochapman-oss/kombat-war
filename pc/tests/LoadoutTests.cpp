#include "Kombat/TestBattle.h"
#include "Scene.h"
#include "Testing.h"

using namespace kombat;

namespace {

constexpr std::array SOLDIERS = {KindId::UaLeader, KindId::UaRifle, KindId::UaGunner, KindId::UaRocket, KindId::UaMedic, KindId::UaPilot};

const Unit& personOf(const Battle& battle, int uid) { return *std::ranges::find(battle.units, std::optional(uid), &Unit::uid); }

} // namespace

TEST("everybody can take along any of it, up to what one person can hold on to, and leave it behind again") {
    for (const KindId who : SOLDIERS) {
        for (std::size_t i = 0; i < COUNT_OF<Load>; i++) {
            const auto load = static_cast<Load>(i);
            const int most = detailsOf(load, who).most;
            Kit kit = kitOf(who);
            for (const int count : {most, 1, 0}) {
                pack(kit, who, load, count);
                CHECK(countOf(kit, who, load) == count);
            }
            pack(kit, who, load, 99);
            CHECK(countOf(kit, who, load) == most);
            pack(kit, who, load, -1);
            CHECK(countOf(kit, who, load) == 0);
            CHECK(!detailsOf(load, who).one.empty() && !detailsOf(load, who).tip.empty() && detailsOf(load, who).many.empty() == (most == 1));
        }
    }
}

TEST("whoever takes a launcher or a grenade along can use it, and carrying bombs does not make a gunner of anybody") {
    for (const KindId who : SOLDIERS) {
        for (const auto& [load, id, canUse] : {std::tuple{Load::Nlaw, WeaponId::Nlaw, true}, std::tuple{Load::Grenades, WeaponId::Frag, true}, std::tuple{Load::Mortar, WeaponId::Mortar60, true}, std::tuple{Load::Bombs, WeaponId::Mortar60, false}}) {
            Kit kit = kitOf(who);
            pack(kit, who, load, 1);
            Battle battle = scene({{0, who, openField().x, openField().z}});
            Unit& unit = unitAt(battle, 0);
            equip(unit, kit);
            CHECK((weaponOf(unit, id) != nullptr) == canUse);
            CHECK(std::ranges::count(weaponsOf(unit), id, &Weapon::id) == (canUse ? 1 : 0)); // not twice for whoever has it by trade
        }
    }
}

TEST("a machine gunner takes belts along, and everybody else magazines") {
    for (const KindId who : SOLDIERS) CHECK(detailsOf(Load::Magazines, who).many == (who == KindId::UaGunner ? "belts" : "magazines"));
}

TEST("a shotgun and a mortar come with what they fire, and new drones replace the old ones") {
    Kit kit = kitOf(KindId::UaPilot);
    pack(kit, KindId::UaPilot, Load::Shotgun, 1);
    pack(kit, KindId::UaPilot, Load::Mortar, 1);
    CHECK(kit.ammo[WeaponId::Shotgun] > 0 && kit.ammo[WeaponId::Mortar60] > 0);
    pack(kit, KindId::UaPilot, Load::Shotgun, 0);
    CHECK(kit.ammo[WeaponId::Shotgun] == 0 && kit.extras.size() == 1);
    pack(kit, KindId::UaPilot, Load::Bombs, 9);
    pack(kit, KindId::UaPilot, Load::Mortar, 1); // the bombs that he has already are enough
    CHECK(countOf(kit, KindId::UaPilot, Load::Bombs) == 9);
    CHECK(countOf(kit, KindId::UaPilot, Load::FibreFpv) > 0);
    pack(kit, KindId::UaPilot, Load::Quadcopter, 2);
    CHECK(countOf(kit, KindId::UaPilot, Load::FibreFpv) == 0 && countOf(kit, KindId::UaPilot, Load::Quadcopter) == 2);
    pack(kit, KindId::UaPilot, Load::FibreFpv, 0); // that he does not have
    CHECK(countOf(kit, KindId::UaPilot, Load::Quadcopter) == 2);
}

TEST("what is suggested comes from the store of the mission, and on the first morning nobody has plates or a drone") {
    for (std::size_t i = 0; i < COUNT_OF<TestMission>; i++) {
        const auto mission = static_cast<TestMission>(i);
        const std::span<const Load> store = storeFor(mission);
        const std::vector<Kit> kits = suggestedKits(mission);
        CHECK(kits.size() == testGroup(mission).size());
        for (std::size_t who = 0; who < kits.size(); who++) {
            for (std::size_t k = 0; k < COUNT_OF<Load>; k++) {
                const auto load = static_cast<Load>(k);
                CHECK(countOf(kits[who], testGroup(mission)[who].kind, load) == 0 || std::ranges::find(store, load) != store.end());
            }
        }
    }
}

TEST("whoever goes under the drones has something against them") {
    const std::vector<Kit> kits = suggestedKits(TestMission::Drones);
    const std::span<const Person> group = testGroup(TestMission::Drones);
    for (const Load load : {Load::Jammer, Load::Shotgun, Load::Quadcopter}) {
        int packed = 0;
        for (std::size_t who = 0; who < kits.size(); who++) packed += countOf(kits[who], group[who].kind, load);
        CHECK(packed > 0);
    }
}

TEST("a battle begins with the kits that were chosen, and any mix is allowed") {
    std::vector<Kit> kits = suggestedKits(TestMission::Raid);
    const std::span<const Person> group = testGroup(TestMission::Raid);
    for (std::size_t i = 0; i < 3; i++) pack(kits[i], group[i].kind, Load::Mortar, 1);
    for (std::size_t i = 3; i < 6; i++) pack(kits[i], group[i].kind, Load::RadioFpv, 2);
    const Battle usual = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1), chosen = newTestBattle(mapOf(MapId::Village), TestMission::Raid, 1, kits);
    for (int uid = 1; uid <= 6; uid++) {
        CHECK((weaponOf(personOf(chosen, uid), WeaponId::Mortar60) != nullptr) == (uid <= 3));
        CHECK(!weaponOf(personOf(usual, uid), WeaponId::Mortar60));
        CHECK((personOf(chosen, uid).flies == KindId::UaRadioFpv) == (uid > 3));
        if (uid <= 3) CHECK(loadOf(personOf(chosen, uid)) > loadOf(personOf(usual, uid)) + 10);
    }
}

TEST("a missile or a drone is a trade of its own, and what anybody can use is not") {
    CHECK(isOfHisTrade(KindId::UaRocket, Load::Nlaw) && !isOfHisTrade(KindId::UaGunner, Load::Nlaw));
    CHECK(isOfHisTrade(KindId::UaPilot, Load::Quadcopter) && !isOfHisTrade(KindId::UaMedic, Load::RadioFpv));
    for (const KindId who : SOLDIERS) {
        for (const Load load : {Load::Plates, Load::Magazines, Load::Shotgun, Load::Mortar, Load::Bombs}) CHECK(isOfHisTrade(who, load));
    }
}

TEST("the guns behind the map answer twice in Hold, once each in Assault, and nowhere else") {
    const auto callsIn = [](TestMission mission) {
        std::vector<std::pair<BatteryId, int>> calls;
        for (const Support& support : newTestBattle(mapOf(MapId::Village), mission, 1).support) calls.emplace_back(support.battery, support.side == 0 ? support.missions : -1);
        return calls;
    };
    using Calls = std::vector<std::pair<BatteryId, int>>;
    CHECK((callsIn(TestMission::Hold) == Calls{{BatteryId::Mortars82, 2}}));
    CHECK((callsIn(TestMission::Assault) == Calls{{BatteryId::Mortars82, 1}, {BatteryId::Howitzers155, 1}}));
    CHECK(callsIn(TestMission::Raid).empty() && callsIn(TestMission::FirstContact).empty());
}
