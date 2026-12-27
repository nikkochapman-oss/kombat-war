// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.

#include "../Tables.h"
#include "Kombat/Kit.h"

namespace kombat {
namespace {

constexpr Weapon t64Weapons[] = {
    {.id = WeaponId::Ap, .name = "3BM42 armour-piercing dart", .shortName = "AP dart", .tip = "Best against tanks. Passes straight through thin armour, so use HEAT on light vehicles.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 700, .acc = 0.92, .shots = 1, .dmg = 70, .pen = 82, .dart = true},
    {.id = WeaponId::Heat, .name = "3BK18M shaped charge", .shortName = "HEAT", .tip = "Punches armour and has a small blast.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.85, .shots = 1, .dmg = 62, .pen = 72, .blast = Rings{3, 6, 10}},
    {.id = WeaponId::He, .name = "3OF26 high-explosive", .shortName = "High explosive", .tip = "For soldiers and light vehicles. Can be aimed at the ground.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 700, .acc = 0.85, .shots = 1, .dmg = 45, .pen = 24, .blast = Rings{10, 20, 34}, .area = true},
    {.id = WeaponId::Atgm, .name = "9M112 Kobra missile", .shortName = "Kobra missile", .tip = "Fired through the gun. Stays accurate at any range.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1000, .min = 100, .acc = 0.8, .shots = 1, .dmg = 75, .pen = 80, .blast = Rings{3, 6, 10}, .ammo = 2, .flat = true},
    {.id = WeaponId::Coax, .name = "PKT 7.62 mm coaxial", .shortName = "PKT 7.62 mm coaxial", .tip = "Best against soldiers. Useless against armour.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 5, .dmg = 6, .pen = 3},
    {.id = WeaponId::Hmg, .name = "NSVT 12.7 mm roof gun", .shortName = "NSVT 12.7 mm roof gun", .tip = "Good against soldiers and light vehicles.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 420, .acc = 0.45, .shots = 3, .dmg = 14, .pen = 11, .ammo = 6},
    {.id = WeaponId::Smoke, .name = "902B Tucha smoke", .shortName = "902B Tucha smoke", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view t64Jobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon t90Weapons[] = {
    {.id = WeaponId::Ap, .name = "3BM60 armour-piercing dart", .shortName = "AP dart", .tip = "Best against tanks. Passes straight through thin armour, so use HEAT on light vehicles.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 750, .acc = 0.94, .shots = 1, .dmg = 70, .pen = 95, .dart = true},
    {.id = WeaponId::Heat, .name = "3BK31 shaped charge", .shortName = "HEAT", .tip = "Punches armour and has a small blast.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.87, .shots = 1, .dmg = 62, .pen = 78, .blast = Rings{3, 6, 10}},
    {.id = WeaponId::He, .name = "3OF82 programmable airburst", .shortName = "Airburst HE", .tip = "Bursts overhead, so trenches give half their usual protection.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 700, .acc = 0.87, .shots = 1, .dmg = 40, .pen = 20, .blast = Rings{10, 22, 38}, .area = true, .airburst = true},
    {.id = WeaponId::Atgm, .name = "9M119M1 Refleks missile", .shortName = "Refleks missile", .tip = "Fired through the gun. Stays accurate at any range.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1100, .min = 100, .acc = 0.88, .shots = 1, .dmg = 78, .pen = 92, .blast = Rings{3, 6, 10}, .ammo = 2, .flat = true},
    {.id = WeaponId::Coax, .name = "PKTM 7.62 mm coaxial", .shortName = "PKTM 7.62 mm coaxial", .tip = "Best against soldiers. Useless against armour.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 5, .dmg = 6, .pen = 3},
    {.id = WeaponId::Hmg, .name = "12.7 mm remote gun", .shortName = "12.7 mm remote gun", .tip = "Good against soldiers and light vehicles.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 420, .acc = 0.45, .shots = 3, .dmg = 14, .pen = 11, .ammo = 6},
    {.id = WeaponId::Smoke, .name = "Smoke grenade launchers", .shortName = "Smoke grenade launchers", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view t90Jobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon btrWeapons[] = {
    {.id = WeaponId::Ap, .name = "2A72 30 mm armour-piercing", .shortName = "30 mm AP", .tip = "Shreds light vehicles. Can hurt a tank from behind.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 550, .acc = 0.7, .shots = 3, .dmg = 18, .pen = 26},
    {.id = WeaponId::He, .name = "2A72 30 mm high-explosive", .shortName = "30 mm HE", .tip = "A three-round burst with small blasts.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.72, .shots = 3, .dmg = 10, .pen = 9, .blast = Rings{2, 4, 7}, .area = true},
    {.id = WeaponId::Coax, .name = "PKTM 7.62 mm coaxial", .shortName = "PKTM 7.62 mm coaxial", .tip = "Best against soldiers. Useless against armour.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 5, .dmg = 6, .pen = 3},
    {.id = WeaponId::Smoke, .name = "902V Tucha smoke", .shortName = "902V Tucha smoke", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view btrJobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon mtlbWeapons[] = {
    {.id = WeaponId::Pkt, .name = "PKT 7.62 mm turret gun", .shortName = "PKT 7.62 mm turret gun", .tip = "Its only weapon. Good against soldiers.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 7, .dmg = 6, .pen = 3},
};
constexpr std::string_view mtlbJobs[] = {"Driver", "Gunner"};
constexpr Weapon bohdanaWeapons[] = {
    {.id = WeaponId::He155, .name = "155 mm high-explosive", .shortName = "155 mm HE", .tip = "Big blast, but lands up to 28 m off. Any friendly unit can spot for it.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 1500, .min = 200, .acc = 0.45, .shots = 1, .dmg = 75, .pen = 48, .blast = Rings{15, 30, 50}, .scatter = 28, .ammo = 4, .area = true, .arc = true, .still = true},
    {.id = WeaponId::Excal, .name = "M982 Excalibur guided shell", .shortName = "Excalibur", .tip = "Lands within a few metres of the aim point. Newer Bohdanas can fire it.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 1500, .min = 200, .acc = 0.93, .shots = 1, .dmg = 80, .pen = 52, .blast = Rings{15, 30, 50}, .scatter = 4, .ammo = 1, .area = true, .arc = true, .still = true, .flat = true},
    {.id = WeaponId::Smoke155, .name = "155 mm smoke shell", .shortName = "155 mm smoke", .tip = "Drops a large smoke screen anywhere on the map.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Main, .need = Need::Any, .range = 1500, .min = 150, .ammo = 2, .clouds = 1, .cloudR = 34, .area = true, .arc = true, .still = true},
};
constexpr std::string_view bohdanaJobs[] = {"Gun chief", "Gunner", "Loader", "Driver"};
constexpr Weapon fpvWeapons[] = {
    {.id = WeaponId::Dive, .name = "PG-7VL shaped charge", .shortName = "Dive attack", .tip = "Searching does not shorten this strike. Hits thin top or side armour.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 500, .acc = 0.92, .shots = 1, .dmg = 62, .pen = 64, .blast = Rings{5, 10, 15}, .area = true, .top = true, .flat = true, .suicide = true},
};
constexpr Weapon ghoulWeapons[] = {
    {.id = WeaponId::Dive, .name = "PG-7VS rocket grenade", .shortName = "Dive attack", .tip = "Searching does not shorten this strike. Hits thin top or side armour.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 480, .acc = 0.8, .shots = 1, .dmg = 50, .pen = 60, .blast = Rings{5, 10, 15}, .area = true, .top = true, .flat = true, .suicide = true},
};
constexpr Weapon lancetWeapons[] = {
    {.id = WeaponId::Dive, .name = "3 kg warhead", .shortName = "Dive attack", .tip = "Searching does not shorten this strike. Hits thin top armour.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 600, .acc = 0.8, .shots = 1, .dmg = 60, .pen = 72, .blast = Rings{8, 16, 25}, .area = true, .top = true, .flat = true, .suicide = true},
};
constexpr Weapon bradleyWeapons[] = {
    {.id = WeaponId::Ap, .name = "25 mm M919 armour-piercing dart", .shortName = "25 mm AP", .tip = "Shreds light vehicles. Can hurt a tank from the side.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.72, .shots = 4, .dmg = 13, .pen = 28},
    {.id = WeaponId::He, .name = "25 mm M792 high-explosive", .shortName = "25 mm HE", .tip = "A four-round burst with small blasts.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.74, .shots = 4, .dmg = 8, .pen = 7, .blast = Rings{1.5, 3, 6}, .area = true},
    {.id = WeaponId::Tow, .name = "BGM-71 TOW missile", .shortName = "TOW missile", .tip = "Kills tanks at long range, but the vehicle must stand still to fire it.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1050, .min = 65, .acc = 0.86, .shots = 1, .dmg = 74, .pen = 86, .blast = Rings{3, 6, 10}, .ammo = 2, .still = true, .flat = true},
    {.id = WeaponId::Coax, .name = "M240C 7.62 mm coaxial", .shortName = "M240C 7.62 mm coaxial", .tip = "Best against soldiers. Useless against armour.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 5, .dmg = 6, .pen = 3},
    {.id = WeaponId::Smoke, .name = "M257 smoke launchers", .shortName = "M257 smoke launchers", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view bradleyJobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon bmd4Weapons[] = {
    {.id = WeaponId::He100, .name = "2A70 100 mm high-explosive", .shortName = "100 mm HE", .tip = "For soldiers and light vehicles. Can be aimed at the ground.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 700, .acc = 0.8, .shots = 1, .dmg = 38, .pen = 20, .blast = Rings{9, 18, 30}, .area = true},
    {.id = WeaponId::Ap, .name = "2A72 30 mm armour-piercing", .shortName = "30 mm AP", .tip = "Shreds light vehicles. Can hurt a tank from behind.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 550, .acc = 0.7, .shots = 3, .dmg = 18, .pen = 26},
    {.id = WeaponId::Arkan, .name = "9M117M1 Arkan missile", .shortName = "Arkan missile", .tip = "Fired through the 100 mm gun. Stays accurate at any range.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1050, .min = 100, .acc = 0.83, .shots = 1, .dmg = 70, .pen = 78, .blast = Rings{3, 6, 10}, .ammo = 2, .flat = true},
    {.id = WeaponId::Coax, .name = "PKT 7.62 mm coaxial", .shortName = "PKT 7.62 mm coaxial", .tip = "Best against soldiers. Useless against armour.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 350, .acc = 0.5, .shots = 5, .dmg = 6, .pen = 3},
    {.id = WeaponId::Smoke, .name = "902V Tucha smoke", .shortName = "902V Tucha smoke", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view bmd4Jobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon gepardWeapons[] = {
    {.id = WeaponId::Flak, .name = "Twin 35 mm Oerlikon, high-explosive", .shortName = "Twin 35 mm", .tip = "Tears drones apart. Also good against soldiers and trucks.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 650, .acc = 0.8, .shots = 5, .dmg = 9, .pen = 9, .antiAir = true},
    {.id = WeaponId::Ap, .name = "35 mm armour-piercing", .shortName = "35 mm AP", .tip = "A small emergency load against light armour.", .icon = WeaponIcon::Ap, .slot = WeaponSlot::Main, .need = Need::Los, .range = 600, .acc = 0.72, .shots = 3, .dmg = 17, .pen = 30, .ammo = 1},
    {.id = WeaponId::Smoke, .name = "76 mm smoke launchers", .shortName = "76 mm smoke launchers", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view gepardJobs[] = {"Commander", "Gunner", "Driver"};
constexpr Weapon mstaWeapons[] = {
    {.id = WeaponId::He152, .name = "152 mm high-explosive", .shortName = "152 mm HE", .tip = "Big blast, but lands up to 28 m off. Any friendly unit can spot for it.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 1500, .min = 200, .acc = 0.45, .shots = 1, .dmg = 72, .pen = 46, .blast = Rings{14, 29, 48}, .scatter = 28, .ammo = 3, .area = true, .arc = true, .still = true},
    {.id = WeaponId::Krasnopol, .name = "Krasnopol guided shell", .shortName = "Krasnopol", .tip = "Lands within a few metres of the aim point.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Spot, .range = 1500, .min = 200, .acc = 0.9, .shots = 1, .dmg = 78, .pen = 52, .blast = Rings{13, 27, 45}, .scatter = 5, .ammo = 1, .area = true, .arc = true, .still = true, .flat = true},
    {.id = WeaponId::Hmg, .name = "NSVT 12.7 mm roof gun", .shortName = "NSVT 12.7 mm roof gun", .tip = "Good against soldiers and light vehicles.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 420, .acc = 0.45, .shots = 3, .dmg = 14, .pen = 11, .ammo = 6},
    {.id = WeaponId::Smoke, .name = "902B Tucha smoke", .shortName = "902B Tucha smoke", .tip = "Fires a wall of smoke 45 m away. Nothing can see or aim through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 60, .ammo = 2, .clouds = 3, .cloudR = 16, .throwTo = 45, .area = true},
};
constexpr std::string_view mstaJobs[] = {"Gun chief", "Gunner", "Loader", "Loader", "Driver"};
constexpr Weapon stugnaWeapons[] = {
    {.id = WeaponId::Stugna, .name = "Stugna-P RK-2S missile", .shortName = "Stugna-P", .tip = "The crew fires by remote control from cover, so a shot does not give it away. Setting up takes 40 m of movement.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1100, .min = 100, .acc = 0.87, .shots = 1, .dmg = 74, .pen = 90, .blast = Rings{3, 6, 10}, .ammo = 3, .setup = 40, .flat = true, .quiet = true},
    {.id = WeaponId::StugnaHe, .name = "Stugna-P RK-2OF high-explosive", .shortName = "Stugna HE", .tip = "For soldiers and light vehicles. Setting up takes 40 m of movement.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1100, .min = 100, .acc = 0.87, .shots = 1, .dmg = 34, .pen = 14, .blast = Rings{7, 14, 24}, .ammo = 1, .setup = 40, .area = true, .flat = true, .quiet = true},
    {.id = WeaponId::Rifle, .name = "AK-74 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view stugnaJobs[] = {"Missile gunner", "Loader", "Lookout"};
constexpr Weapon kornetWeapons[] = {
    {.id = WeaponId::Kornet, .name = "9M133 Kornet missile", .shortName = "Kornet", .tip = "Goes through any tank’s front. Setting up takes 40 m of movement.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1150, .min = 100, .acc = 0.88, .shots = 1, .dmg = 78, .pen = 98, .blast = Rings{3, 6, 10}, .ammo = 3, .setup = 40, .flat = true},
    {.id = WeaponId::KornetTb, .name = "Kornet thermobaric missile", .shortName = "Thermobaric", .tip = "For soldiers and light vehicles. Setting up takes 40 m of movement.", .icon = WeaponIcon::He, .slot = WeaponSlot::Main, .need = Need::Los, .range = 1150, .min = 100, .acc = 0.88, .shots = 1, .dmg = 36, .pen = 14, .blast = Rings{8, 16, 26}, .ammo = 1, .setup = 40, .area = true, .flat = true},
    {.id = WeaponId::Rifle, .name = "AK-12 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view kornetJobs[] = {"Missile gunner", "Loader", "Lookout"};
constexpr Weapon verbaWeapons[] = {
    {.id = WeaponId::Verba, .name = "9K333 Verba missile", .shortName = "Verba", .tip = "Hits drones only, even the high ones that spot for artillery.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 650, .acc = 0.65, .shots = 1, .dmg = 60, .pen = 10, .ammo = 2, .flat = true, .antiAir = true, .airOnly = true},
    {.id = WeaponId::Rifle, .name = "AK-12 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view verbaJobs[] = {"Missile gunner", "Loader"};
constexpr Weapon uaSquadWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-74 rifles and PKM", .shortName = "Rifles and PKM", .tip = "Every soldier fires, so a smaller squad hits less.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 280, .acc = 0.5, .perMan = 1.2, .dmg = 1, .pen = 2},
    {.id = WeaponId::Nlaw, .name = "NLAW anti-tank missile", .shortName = "NLAW", .tip = "Flies over the tank and strikes its thin roof.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 400, .min = 20, .acc = 0.85, .shots = 1, .dmg = 66, .pen = 68, .blast = Rings{3, 6, 9}, .ammo = 1, .top = true},
    {.id = WeaponId::Frag, .name = "M67 fragmentation grenade", .shortName = "M67 grenade", .tip = "Lethal to 5 m and still dangerous at 15 m. Check your own soldiers.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 35, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{5, 10, 15}, .scatter = 4, .ammo = 3, .area = true, .arc = true},
    {.id = WeaponId::Smokeg, .name = "M18 smoke grenade", .shortName = "M18 smoke", .tip = "Hides a crossing for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 35, .ammo = 2, .clouds = 1, .cloudR = 13, .area = true, .arc = true},
};
constexpr std::string_view uaSquadJobs[] = {"Squad leader", "NLAW gunner", "Machine gunner", "Medic", "Soldier", "Soldier"};
constexpr Weapon ruSquadWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-12 rifles and PKP", .shortName = "Rifles and PKP", .tip = "Every soldier fires, so a smaller squad hits less.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 280, .acc = 0.5, .perMan = 1.2, .dmg = 1, .pen = 2},
    {.id = WeaponId::Rpg, .name = "RPG-7V2 with PG-7VR tandem rocket", .shortName = "RPG-7V2", .tip = "Hits hard from the side. Weak against a tank’s front.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Los, .range = 260, .min = 15, .acc = 0.72, .shots = 1, .dmg = 58, .pen = 74, .blast = Rings{3, 6, 9}, .ammo = 2, .area = true},
    {.id = WeaponId::Frag, .name = "RGN fragmentation grenade", .shortName = "RGN grenade", .tip = "Goes off on impact. Check your own soldiers.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 35, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{4, 9, 14}, .scatter = 4, .ammo = 3, .area = true, .arc = true},
    {.id = WeaponId::Smokeg, .name = "RDG-2 smoke grenade", .shortName = "RDG-2 smoke", .tip = "Hides a crossing for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 35, .ammo = 2, .clouds = 1, .cloudR = 13, .area = true, .arc = true},
};
constexpr std::string_view ruSquadJobs[] = {"Squad leader", "RPG gunner", "Machine gunner", "Medic", "Soldier", "Soldier"};
constexpr Weapon fpvTeamWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-74 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view fpvTeamJobs[] = {"Drone pilot", "Assistant pilot"};
constexpr Weapon ghoulTeamWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-12 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view ghoulTeamJobs[] = {"Drone pilot", "Assistant pilot"};
constexpr Weapon lancetTeamWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-12 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view lancetTeamJobs[] = {"Drone pilot", "Assistant pilot"};
constexpr Weapon lelekaTeamWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-74 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view lelekaTeamJobs[] = {"Drone pilot", "Assistant pilot"};
constexpr Weapon zalaTeamWeapons[] = {
    {.id = WeaponId::Rifle, .name = "AK-12 rifles", .shortName = "Rifles", .tip = "For self-defence. Every soldier fires.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 250, .acc = 0.45, .perMan = 1, .dmg = 1, .pen = 2},
};
constexpr std::string_view zalaTeamJobs[] = {"Drone pilot", "Assistant pilot"};
constexpr Weapon uaLeaderWeapons[] = {
    {.id = WeaponId::Ak, .name = "AK-74", .shortName = "AK-74", .tip = "The closer, the better.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 3.1, .kgEach = 0.551},
    {.id = WeaponId::Frag, .name = "M67 fragmentation grenade", .shortName = "Grenade", .tip = "Thrown over walls. Check who stands near.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 32, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{5, 10, 15}, .scatter = 3, .ammo = 2, .area = true, .arc = true, .points = 4, .kgEach = 0.4},
    {.id = WeaponId::Smokeg, .name = "M18 smoke grenade", .shortName = "Smoke", .tip = "Nothing sees or aims through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 32, .ammo = 2, .clouds = 1, .cloudR = 11, .area = true, .arc = true, .points = 3, .kgEach = 0.54},
};
constexpr std::string_view uaLeaderJobs[] = {"Squad leader"};
constexpr Item uaLeaderGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon uaRifleWeapons[] = {
    {.id = WeaponId::Ak, .name = "AK-74", .shortName = "AK-74", .tip = "The closer, the better.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 3.1, .kgEach = 0.551},
    {.id = WeaponId::Law, .name = "M72 light anti-tank weapon", .shortName = "M72", .tip = "Light and short-ranged. Good against light vehicles, and against a tank only from the side or behind.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Los, .range = 130, .min = 10, .acc = 0.72, .shots = 1, .dmg = 50, .pen = 54, .blast = Rings{3, 5, 8}, .ammo = 1, .area = true, .points = 6, .kgEach = 3.6},
    {.id = WeaponId::Frag, .name = "M67 fragmentation grenade", .shortName = "Grenade", .tip = "Thrown over walls. Check who stands near.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 32, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{5, 10, 15}, .scatter = 3, .ammo = 2, .area = true, .arc = true, .points = 4, .kgEach = 0.4},
    {.id = WeaponId::Smokeg, .name = "M18 smoke grenade", .shortName = "Smoke", .tip = "Nothing sees or aims through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 32, .ammo = 2, .clouds = 1, .cloudR = 11, .area = true, .arc = true, .points = 3, .kgEach = 0.54},
};
constexpr std::string_view uaRifleJobs[] = {"Rifleman"};
constexpr Item uaRifleGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon uaGunnerWeapons[] = {
    {.id = WeaponId::Pk, .name = "PKM", .shortName = "PKM", .tip = "Seven rounds. Keeps heads down over a whole patch of ground, and can lay a final protective line.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 280, .acc = 0.27, .shots = 7, .dmg = 6, .pen = 3, .falloff = 0.65, .points = 6, .magazine = 100, .spares = 2, .spends = 25, .reload = 4, .kg = 7.5, .kgEach = 3.4},
    {.id = WeaponId::Frag, .name = "M67 fragmentation grenade", .shortName = "Grenade", .tip = "Thrown over walls. Check who stands near.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 32, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{5, 10, 15}, .scatter = 3, .ammo = 2, .area = true, .arc = true, .points = 4, .kgEach = 0.4},
};
constexpr std::string_view uaGunnerJobs[] = {"Machine gunner"};
constexpr Item uaGunnerGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon uaRocketWeapons[] = {
    {.id = WeaponId::Ak, .name = "AKS-74U", .shortName = "AKS-74U", .tip = "Short and light, for a man who carries something heavier.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 2.7, .kgEach = 0.551},
    {.id = WeaponId::Nlaw, .name = "NLAW anti-tank missile", .shortName = "NLAW", .tip = "Flies over the tank and strikes its thin roof.", .icon = WeaponIcon::Missile, .slot = WeaponSlot::Main, .need = Need::Los, .range = 260, .min = 20, .acc = 0.85, .shots = 1, .dmg = 66, .pen = 68, .blast = Rings{3, 6, 9}, .ammo = 1, .top = true, .points = 7, .kgEach = 12.5},
    {.id = WeaponId::Frag, .name = "M67 fragmentation grenade", .shortName = "Grenade", .tip = "Thrown over walls. Check who stands near.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 32, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{5, 10, 15}, .scatter = 3, .ammo = 2, .area = true, .arc = true, .points = 4, .kgEach = 0.4},
};
constexpr std::string_view uaRocketJobs[] = {"NLAW gunner"};
constexpr Item uaRocketGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon uaMedicWeapons[] = {
    {.id = WeaponId::Ak, .name = "AKS-74U", .shortName = "AKS-74U", .tip = "Short and light, for somebody with other work to do.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 2.7, .kgEach = 0.551},
    {.id = WeaponId::Smokeg, .name = "M18 smoke grenade", .shortName = "Smoke", .tip = "Nothing sees or aims through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 32, .ammo = 2, .clouds = 1, .cloudR = 11, .area = true, .arc = true, .points = 3, .kgEach = 0.54},
};
constexpr std::string_view uaMedicJobs[] = {"Medic"};
constexpr Item uaMedicGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon uaPilotWeapons[] = {
    {.id = WeaponId::Ak, .name = "AKS-74U", .shortName = "AKS-74U", .tip = "For self-defence.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 2.7, .kgEach = 0.551},
};
constexpr std::string_view uaPilotJobs[] = {"Drone pilot"};
constexpr Item uaPilotGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon ruRifleWeapons[] = {
    {.id = WeaponId::Ak, .name = "AK-12", .shortName = "AK-12", .tip = "The closer, the better.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 3.3, .kgEach = 0.551},
    {.id = WeaponId::Frag, .name = "RGN fragmentation grenade", .shortName = "Grenade", .tip = "Thrown over walls. Check who stands near.", .icon = WeaponIcon::He, .slot = WeaponSlot::Bonus, .need = Need::Los, .range = 32, .acc = 0.8, .shots = 1, .dmg = 4, .pen = 3, .blast = Rings{4, 9, 14}, .scatter = 3, .ammo = 2, .area = true, .arc = true, .points = 4, .kgEach = 0.31},
    {.id = WeaponId::Smokeg, .name = "RDG-2 smoke grenade", .shortName = "Smoke", .tip = "Nothing sees or aims through it for 2 rounds.", .icon = WeaponIcon::Smoke, .slot = WeaponSlot::Bonus, .need = Need::Any, .range = 32, .ammo = 2, .clouds = 1, .cloudR = 11, .area = true, .arc = true, .points = 3, .kgEach = 0.54},
};
constexpr std::string_view ruRifleJobs[] = {"Rifleman"};
constexpr Item ruRifleGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon ruGunnerWeapons[] = {
    {.id = WeaponId::Pk, .name = "PKP Pecheneg", .shortName = "PKP Pecheneg", .tip = "Seven rounds. Keeps heads down over a whole patch of ground, and can lay a final protective line.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 280, .acc = 0.27, .shots = 7, .dmg = 6, .pen = 3, .falloff = 0.65, .points = 6, .magazine = 100, .spares = 2, .spends = 25, .reload = 4, .kg = 8.2, .kgEach = 3.4},
};
constexpr std::string_view ruGunnerJobs[] = {"Machine gunner"};
constexpr Item ruGunnerGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};
constexpr Weapon ruRocketWeapons[] = {
    {.id = WeaponId::Ak, .name = "AK-12", .shortName = "AK-12", .tip = "The closer, the better.", .icon = WeaponIcon::Mg, .slot = WeaponSlot::Main, .need = Need::Los, .range = 230, .acc = 0.46, .shots = 3, .dmg = 1, .pen = 2, .falloff = 0.8, .points = 5, .magazine = 30, .spares = 6, .spends = 10, .reload = 2, .kg = 3.3, .kgEach = 0.551},
    {.id = WeaponId::Rpg, .name = "RPG-7V2 with PG-7VL rocket", .shortName = "RPG-7V2", .tip = "Hits hard from the side. Weak against the front of a tank.", .icon = WeaponIcon::Heat, .slot = WeaponSlot::Main, .need = Need::Los, .range = 160, .min = 12, .acc = 0.66, .shots = 1, .dmg = 56, .pen = 64, .blast = Rings{3, 6, 9}, .ammo = 2, .area = true, .points = 7, .kg = 6.3, .kgEach = 2.6},
};
constexpr std::string_view ruRocketJobs[] = {"RPG gunner"};
constexpr Item ruRocketGear[] = {Item::Helmet, Item::Vest, Item::Plates, Item::Radio};

constexpr EnumArray<KindId, UnitKind> ALL_KINDS{{{
    {.id = KindId::T64, .name = "T-64BV", .type = "Main Battle Tank", .description = "Ukraine's most numerous main battle tank — a 1970s Soviet-designed machine continuously upgraded with explosive reactive armor, still fighting on the front lines against Russia's more modern T-72 and T-80 variants. The T-64 was designed at the Kharkiv Morozov Design Bureau in Ukraine, making it the only Soviet-era main battle tank designed on Ukrainian soil — now defending it. Main battle tank of the Ukrainian Ground Forces fitted with Kontakt-1 ERA and a 125mm smoothbore gun.", .senseNote = "Older day and night sights", .faction = Faction::UA, .hp = 100, .armour = {70, 38, 22, 20}, .move = 300, .drive = Drive::Track, .sight = 430, .sense = 2, .eye = 2.4, .size = 4.5, .weapons = t64Weapons, .jobs = t64Jobs, .worth = 10, .price = 12},
    {.id = KindId::T90, .name = "T-90M 'Proryv'", .type = "Advanced Main Battle Tank", .description = "Russia's most advanced active battle tank — featuring explosive reactive armor, a thermal-stealth coating called Nakidka that hides it from infrared cameras, and a digital fire control system. Deeply modernized armored platform outfitted with modular Relikt explosive reactive armor, the Kalina automated combat fire control matrix, and Nakidka thermal stealth coating.", .senseNote = "Thermal sights and digital fire control", .faction = Faction::RU, .hp = 100, .armour = {84, 52, 28, 36}, .move = 300, .drive = Drive::Track, .sight = 450, .sense = 4, .eye = 2.4, .size = 4.8, .weapons = t90Weapons, .jobs = t90Jobs, .worth = 11, .price = 15},
    {.id = KindId::Btr, .name = "BTR-82A", .type = "Wheeled Armored Personnel Carrier", .description = "Russia's standard armored troop carrier — a wheeled, lightly armored vehicle that transports infantry into battle behind a large-caliber gun, widely seen in Russian assault footage from Ukraine. Amphibious 8x8 wheeled personnel carrier upgraded with a stabilized 30mm 2A72 autocannon and thermal targeting sights for active front-line infantry support.", .senseNote = "Thermal gunner’s sight", .faction = Faction::RU, .swims = true, .hp = 70, .armour = {16, 8, 6, 5}, .move = 380, .drive = Drive::Wheel, .seats = 7, .sight = 400, .sense = 3, .eye = 2.8, .size = 4.6, .weapons = btrWeapons, .jobs = btrJobs, .worth = 7, .price = 8},
    {.id = KindId::Mtlb, .name = "MT-LB", .type = "Light Multi-Purpose Armored Towing Vehicle", .description = "An old Soviet tracked vehicle used as a battlefield workhorse by both Russia and Ukraine — seen carrying troops, towing guns, and fitted with improvised weapons such as ZU-23 anti-aircraft guns and Grad rocket launchers. Classic tracked auxiliary armored tractor, widely deployed in various utility, logistics, and improvised weapons-carrying roles across active frontlines.", .senseNote = "Basic periscopes only", .faction = Faction::UA, .swims = true, .hp = 65, .armour = {10, 7, 6, 4}, .move = 360, .drive = Drive::Track, .seats = 11, .sight = 360, .sense = 1, .eye = 2, .size = 4.2, .weapons = mtlbWeapons, .jobs = mtlbJobs, .worth = 5, .price = 5},
    {.id = KindId::Bohdana, .name = "2S22 Bohdana", .type = "Self-Propelled 155mm Howitzer", .description = "Ukraine's proudest domestic artillery achievement — a 155mm self-propelled howitzer built entirely in Ukrainian factories on a six-wheel-drive KrAZ truck chassis, firing NATO-standard shells up to 60 km. Unlike Soviet-era artillery, the Bohdana can fire Western GPS-guided shells for precision strikes. Ukraine produced 154 Bohdana howitzers in 2024 alone — the strongest evidence that Ukrainian defence manufacturing survived and expanded under wartime conditions. Named after the Ukrainian word for 'gift of God.'", .senseNote = "Relies on others to find targets", .faction = Faction::UA, .hp = 55, .armour = {6, 4, 4, 3}, .move = 260, .drive = Drive::Wheel, .sight = 260, .sense = 1, .eye = 3, .size = 6, .weapons = bohdanaWeapons, .jobs = bohdanaJobs, .worth = 9, .price = 9},
    {.id = KindId::Fpv, .name = "FPV Fiber-Optic Drone", .type = "Tactically Modified Strike Drone", .description = "A first-person-view attack drone guided by a physical fiber-optic cable instead of radio signals, making it completely immune to electronic jamming — one of the most innovative adaptations of the Ukraine war. Innovative wire-guided strike drone employing physical fiber-optic cabling, rendering it completely immune to active electronic warfare (EW) jamming systems.", .senseNote = "Live camera", .faction = Faction::UA, .air = true, .hp = 10, .armour = {0, 0, 0, 0}, .move = 520, .drive = Drive::Air, .sight = 480, .sense = 3, .eye = 45, .size = 2, .weapons = fpvWeapons, .worth = 2.5, .price = 0.5},
    {.id = KindId::Ghoul, .name = "FPV Ghoul (Upyr)", .type = "Wireless Strike Quadcopter", .description = "A cheap Russian first-person-view attack drone carrying a rocket-grenade explosive, flown by a pilot wearing goggles — deployed by the thousands to destroy Ukrainian infantry and light vehicles at close range. Prominent tactical strike quadcopter carrying high-explosive RPG warheads, deploying dynamic frequency-hopping channels to bypass local electronic defense grids.", .senseNote = "Live camera", .faction = Faction::RU, .air = true, .hp = 10, .armour = {0, 0, 0, 0}, .move = 480, .drive = Drive::Air, .sight = 460, .sense = 3, .eye = 45, .size = 2, .weapons = ghoulWeapons, .worth = 2.5},
    {.id = KindId::Lancet, .name = "Lancet-3", .type = "Loitering Munition Dagger", .description = "A Russian loitering drone that circles over the battlefield and then nose-dives into its target at high speed, destroying Ukrainian artillery pieces and vehicles that are costly and difficult to replace. Advanced precision loitering weapon featuring cross-wing stabilizers and optical-electronic tracking to execute high-speed diving strikes against counter-battery artillery.", .senseNote = "Stabilised camera with target tracking", .faction = Faction::RU, .air = true, .hp = 12, .armour = {0, 0, 0, 0}, .move = 750, .drive = Drive::Air, .sight = 560, .sense = 4, .eye = 60, .size = 2.4, .weapons = lancetWeapons, .worth = 3.5},
    {.id = KindId::Bradley, .name = "M2 Bradley", .type = "Tracked Infantry Fighting Vehicle", .description = "The American fighting vehicle that Ukrainian crews made famous in close fights around Avdiivka. It carries six soldiers, a fast 25 mm chain gun and two TOW missiles that can stop a tank from three kilometres away. Its thermal sights let the crew see first at night. ODIN describes the base M2; Ukraine uses the later M2A2 ODS.", .senseNote = "Thermal sight for gunner and commander", .faction = Faction::UA, .hp = 95, .armour = {32, 20, 9, 6}, .move = 340, .drive = Drive::Track, .seats = 6, .sight = 440, .sense = 4, .eye = 3, .size = 4.6, .weapons = bradleyWeapons, .jobs = bradleyJobs, .worth = 8.5, .price = 11},
    {.id = KindId::Bmd4, .name = "BMD-4", .type = "Airborne Infantry Fighting Vehicle", .description = "The Russian airborne troops' fighting vehicle: light enough to drop by parachute, able to swim, and armed like a much bigger machine with a 100 mm gun, a 30 mm autocannon and gun-launched missiles. The price is thin armour. Most of those seen in Ukraine are the modernised BMD-4M.", .senseNote = "Thermal sights for gunner and commander", .faction = Faction::RU, .swims = true, .hp = 60, .armour = {12, 7, 6, 4}, .move = 380, .drive = Drive::Track, .seats = 6, .sight = 430, .sense = 4, .eye = 2.5, .size = 4.4, .weapons = bmd4Weapons, .jobs = bmd4Jobs, .worth = 8, .price = 10},
    {.id = KindId::Gepard, .name = "Flakpanzer Gepard", .type = "Self-Propelled Anti-Aircraft Gun", .description = "A German Cold War anti-aircraft tank that turned out to be one of the best answers to cheap drones. Its radar finds targets 15 km out, and twin 35 mm guns fire 1,100 rounds a minute, far cheaper than a missile. Ukraine uses it to protect cities, power stations and troops from Shahed-type drones.", .senseNote = "Search radar finds drones 750 m away", .faction = Faction::UA, .hp = 75, .armour = {14, 10, 8, 4}, .move = 310, .drive = Drive::Track, .sight = 360, .radar = 750, .sense = 5, .eye = 3.2, .size = 4.8, .post = 170, .weapons = gepardWeapons, .jobs = gepardJobs, .worth = 7, .price = 8},
    {.id = KindId::Msta, .name = "2S19M2 Msta-SM2", .type = "Self-Propelled 152mm Howitzer", .description = "The backbone of Russian tube artillery: a tracked, turreted 152 mm howitzer with automated fire control that can fire up to ten rounds a minute. It uses ordinary high-explosive shells as well as the laser-guided Krasnopol, usually with a drone finding the target.", .senseNote = "Relies on others to find targets", .faction = Faction::RU, .hp = 72, .armour = {10, 8, 6, 4}, .move = 240, .drive = Drive::Track, .sight = 260, .sense = 1, .eye = 3, .size = 5.6, .weapons = mstaWeapons, .jobs = mstaJobs, .worth = 9, .price = 11},
    {.id = KindId::Leleka, .name = "Leleka-100M2R", .type = "Reconnaissance UAV", .description = "A small Ukrainian fixed-wing spotter drone named after the stork. It circles for up to five hours with a zoom and a thermal camera, finds targets and corrects artillery fire. The M2R version switches to inertial navigation when satellite signals are jammed.", .senseNote = "25x zoom camera with target tracking", .faction = Faction::UA, .air = true, .high = true, .hp = 10, .armour = {0, 0, 0, 0}, .move = 600, .drive = Drive::Air, .sight = 680, .sense = 5, .eye = 70, .size = 2.6, .post = 60, .worth = 4, .price = 1},
    {.id = KindId::Zala, .name = "ZALA 421-16E2", .type = "Reconnaissance UAV", .description = "A quiet Russian flying-wing spotter drone. It stays up for more than four hours, finds targets for artillery and Lancet drones, and films the result. Ukrainian air defence and interceptor drones hunt it because its absence blinds the guns behind it.", .senseNote = "Stabilised zoom camera", .faction = Faction::RU, .air = true, .high = true, .hp = 10, .armour = {0, 0, 0, 0}, .move = 640, .drive = Drive::Air, .sight = 660, .sense = 5, .eye = 70, .size = 2.6, .post = 60, .worth = 4},
    {.id = KindId::Stugna, .name = "Stugna-P", .type = "Anti-Tank Missile Team", .description = "Ukraine's own laser-guided anti-tank missile, also called Skif. The launcher stands on a tripod while the crew sits up to 50 metres away with a remote control and a screen, so return fire hits an empty launcher. Its RK-2S tandem warhead goes through about 800 mm of armour.", .senseNote = "Thermal sight on the launcher", .faction = Faction::UA, .inf = true, .team = true, .men = 3, .hp = 300, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 420, .sense = 3, .eye = 1.7, .size = 4, .post = 260, .weapons = stugnaWeapons, .jobs = stugnaJobs, .worth = 5, .price = 6},
    {.id = KindId::Kornet, .name = "9M133 Kornet", .type = "Anti-Tank Missile Team", .description = "Russia's heavy portable anti-tank missile. It rides a laser beam to targets up to about five kilometres away, and its tandem warhead is built to defeat reactive armour. A thermobaric version is used against bunkers and buildings. A trained crew sets it up in under a minute.", .senseNote = "1PN79 thermal sight", .faction = Faction::RU, .inf = true, .team = true, .men = 3, .hp = 300, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 420, .sense = 3, .eye = 1.7, .size = 4, .post = 260, .weapons = kornetWeapons, .jobs = kornetJobs, .worth = 5, .price = 6},
    {.id = KindId::Verba, .name = "9K333 Verba", .type = "Portable Air Defence Missile", .description = "Russia's newest shoulder-fired anti-aircraft missile. Its seeker looks in three bands at once, which makes it harder to fool with flares and better at finding faint targets such as drones.", .senseNote = "Infrared sight finds drones 550 m away", .faction = Faction::RU, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 120, .drive = Drive::Foot, .sight = 330, .radar = 550, .sense = 3, .eye = 1.7, .size = 4, .post = 170, .weapons = verbaWeapons, .jobs = verbaJobs, .worth = 4, .price = 4},
    {.id = KindId::UaSquad, .name = "Ukrainian rifle squad", .type = "Infantry", .description = "Six soldiers on foot. They move slowly but can cross woods and trenches easily, hide well, and carry the NLAW, which attacks a tank from above.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 6, .hp = 600, .armour = {0, 0, 0, 0}, .move = 120, .drive = Drive::Foot, .sight = 330, .sense = 2, .eye = 1.7, .size = 5, .weapons = uaSquadWeapons, .jobs = uaSquadJobs, .worth = 5, .price = 4},
    {.id = KindId::RuSquad, .name = "Russian motor rifle squad", .type = "Infantry", .description = "Six soldiers on foot. They hide well in woods and trenches, and their RPG-7V2 is dangerous to armour from the side at close range.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::RU, .inf = true, .men = 6, .hp = 600, .armour = {0, 0, 0, 0}, .move = 120, .drive = Drive::Foot, .sight = 330, .sense = 2, .eye = 1.7, .size = 5, .weapons = ruSquadWeapons, .jobs = ruSquadJobs, .worth = 5, .price = 4},
    {.id = KindId::FpvTeam, .name = "FPV drone team", .type = "Drone pilots", .description = "A pilot and an assistant with five fiber-optic attack drones. They fly one at a time from well behind the front. While one is up they can do nothing else, so keep them out of sight.", .senseNote = "Sees through the drone while it flies", .faction = Faction::UA, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 330, .sense = 3, .eye = 1.7, .size = 4, .post = 420, .drones = DroneLoad{KindId::Fpv, 5}, .weapons = fpvTeamWeapons, .jobs = fpvTeamJobs, .worth = 6, .price = 5},
    {.id = KindId::GhoulTeam, .name = "Ghoul drone team", .type = "Drone pilots", .description = "A pilot and an assistant with four Ghoul attack drones, flown one at a time. Find the two of them and the drones stop coming.", .senseNote = "Sees through the drone while it flies", .faction = Faction::RU, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 330, .sense = 3, .eye = 1.7, .size = 4, .post = 420, .drones = DroneLoad{KindId::Ghoul, 4}, .weapons = ghoulTeamWeapons, .jobs = ghoulTeamJobs, .worth = 6, .price = 5},
    {.id = KindId::LancetTeam, .name = "Lancet drone team", .type = "Drone pilots", .description = "Two operators with a launch rail and two Lancet-3 loitering munitions. They look for tanks and howitzers.", .senseNote = "Sees through the drone while it flies", .faction = Faction::RU, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 330, .sense = 3, .eye = 1.7, .size = 4, .post = 420, .drones = DroneLoad{KindId::Lancet, 2}, .weapons = lancetTeamWeapons, .jobs = lancetTeamJobs, .worth = 6, .price = 6},
    {.id = KindId::LelekaTeam, .name = "Leleka drone team", .type = "Drone pilots", .description = "Two operators with two Leleka-100 reconnaissance drones. The drone finds targets for everyone and makes artillery land closer.", .senseNote = "Sees through the drone while it flies", .faction = Faction::UA, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 330, .sense = 3, .eye = 1.7, .size = 4, .post = 420, .drones = DroneLoad{KindId::Leleka, 2}, .weapons = lelekaTeamWeapons, .jobs = lelekaTeamJobs, .worth = 5, .price = 5},
    {.id = KindId::ZalaTeam, .name = "ZALA drone team", .type = "Drone pilots", .description = "Two operators with two ZALA reconnaissance drones, which find targets for the howitzers and the Lancets.", .senseNote = "Sees through the drone while it flies", .faction = Faction::RU, .inf = true, .team = true, .men = 2, .hp = 200, .armour = {0, 0, 0, 0}, .move = 110, .drive = Drive::Foot, .sight = 330, .sense = 3, .eye = 1.7, .size = 4, .post = 420, .drones = DroneLoad{KindId::Zala, 2}, .weapons = zalaTeamWeapons, .jobs = zalaTeamJobs, .worth = 5, .price = 4},
    {.id = KindId::UaLeader, .name = "Squad leader", .type = "Soldier", .description = "Leads the group, carries the radio and an AK-74 with a rifle sight. Ukrainian squad leaders are often sergeants who decide for themselves, since orders from above may come too late.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 3, .eye = 1.6, .size = 1.5, .weapons = uaLeaderWeapons, .jobs = uaLeaderJobs, .gear = uaLeaderGear, .worth = 3, .price = 2},
    {.id = KindId::UaRifle, .name = "Rifleman", .type = "Soldier", .description = "An AK-74 in 5.45 mm and one M72, a throwaway rocket that weighs less than four kilograms. Its warhead goes through about 300 mm of steel: plenty for a troop carrier, but a tank must be hit from the side or behind.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = uaRifleWeapons, .jobs = uaRifleJobs, .gear = uaRifleGear, .worth = 2, .price = 1},
    {.id = KindId::UaGunner, .name = "Machine gunner", .type = "Soldier", .description = "Carries a PKM in 7.62 x 54 mm. A machine gunner is given a left and a right limit, his sector of fire, and covers it so that the others can move.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = uaGunnerWeapons, .jobs = uaGunnerJobs, .gear = uaGunnerGear, .worth = 3, .price = 2},
    {.id = KindId::UaRocket, .name = "NLAW gunner", .type = "Soldier", .description = "The NLAW is aimed by following the target for a few seconds. The missile then flies about a metre over the tank and fires its charge down into the roof.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = uaRocketWeapons, .jobs = uaRocketJobs, .gear = uaRocketGear, .worth = 3, .price = 2},
    {.id = KindId::UaMedic, .name = "Medic", .type = "Soldier", .description = "Stops bleeding with tourniquets and packed gauze, then gets the casualty out. Drones have made that journey the most dangerous part of a medic’s work.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = uaMedicWeapons, .jobs = uaMedicJobs, .gear = uaMedicGear, .worth = 2.5, .price = 2},
    {.id = KindId::UaPilot, .name = "Drone pilot", .type = "Soldier", .description = "Flies FPV drones with goggles on, so somebody else has to watch the door. The fibre-optic kind trails a thin glass cable and cannot be jammed.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::UA, .inf = true, .team = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 3, .eye = 1.6, .size = 1.5, .drones = DroneLoad{KindId::Fpv, 3}, .weapons = uaPilotWeapons, .jobs = uaPilotJobs, .gear = uaPilotGear, .worth = 3, .price = 2},
    {.id = KindId::RuRifle, .name = "Rifleman", .type = "Soldier", .description = "An AK-12 in 5.45 mm. Many are sent forward after very little training, to find mines and to draw fire, so that others can see who is shooting.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::RU, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = ruRifleWeapons, .jobs = ruRifleJobs, .gear = ruRifleGear, .worth = 2, .price = 1},
    {.id = KindId::RuGunner, .name = "Machine gunner", .type = "Soldier", .description = "The PKP is a PKM with a heavy barrel that is cooled by air, so it can go on firing for longer without a change.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::RU, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = ruGunnerWeapons, .jobs = ruGunnerJobs, .gear = ruGunnerGear, .worth = 3, .price = 2},
    {.id = KindId::RuRocket, .name = "RPG gunner", .type = "Soldier", .description = "The PG-7VL rocket goes through about 500 mm of steel. The launcher throws a cloud of dust behind the man, which gives him away at once.", .senseNote = "Eyes, ears and binoculars", .faction = Faction::RU, .inf = true, .men = 1, .hp = 100, .armour = {0, 0, 0, 0}, .move = 48, .drive = Drive::Foot, .sight = 240, .sense = 2, .eye = 1.6, .size = 1.5, .weapons = ruRocketWeapons, .jobs = ruRocketJobs, .gear = ruRocketGear, .worth = 3, .price = 2},
}}};

constexpr EnumArray<PropId, PropKind> ALL_PROPS{{{
    {.name = "a wrecked car", .halfWidth = 1, .halfLength = 2.2, .height = 1.4, .solid = true},
    {.name = "a wrecked bus", .halfWidth = 1.4, .halfLength = 4.2, .height = 2.9, .solid = true},
    {.name = "a burnt-out tank", .halfWidth = 1.8, .halfLength = 3.4, .height = 2.2, .solid = true},
    {.name = "a tractor", .halfWidth = 1.2, .halfLength = 2, .height = 2.4, .solid = true},
    {.name = "sandbags", .halfWidth = 3, .halfLength = 0.7, .height = 1.2, .solid = true},
    {.name = "concrete blocks", .halfWidth = 2.6, .halfLength = 0.7, .height = 1.1, .solid = true},
    {.name = "a tank trap", .halfWidth = 1, .halfLength = 1, .height = 1.3, .solid = true},
    {.name = "a log pile", .halfWidth = 2.6, .halfLength = 1.2, .height = 1.5, .solid = true},
    {.name = "straw bales", .halfWidth = 2.4, .halfLength = 1.3, .height = 1.6, .solid = true},
    {.name = "barrels", .halfWidth = 1.4, .halfLength = 1.1, .height = 1.1, .solid = true},
    {.name = "crates", .halfWidth = 1.6, .halfLength = 1.2, .height = 1.6, .solid = true},
    {.name = "rubble", .halfWidth = 3, .halfLength = 2.4, .height = 1.2, .solid = true},
    {.name = "a mine cart", .halfWidth = 0.9, .halfLength = 1.6, .height = 1.4, .solid = true},
    {.name = "a well", .halfWidth = 0.9, .halfLength = 0.9, .height = 2.2, .solid = true},
    {.name = "a shell crater", .halfWidth = 2.4, .halfLength = 2.4, .height = 0},
}}};

constexpr EnumArray<Item, ItemKind> ALL_ITEMS{{{
    {"Helmet", "Stops splinters, not rifle bullets.", 1.3},
    {"Vest", "Keeps splinters out of the chest and the neck.", 3},
    {"Two plates", "Stop a rifle bullet once or twice. They are most of the weight.", 7},
    {"Radio", "Without one, nobody hears him from far away.", 0.323},
}}};

constexpr KindId UAForces[] = {KindId::T64, KindId::Mtlb, KindId::UaSquad, KindId::UaSquad, KindId::Bohdana, KindId::FpvTeam, KindId::FpvTeam};
constexpr KindId RUForces[] = {KindId::T90, KindId::Btr, KindId::RuSquad, KindId::RuSquad, KindId::RuSquad, KindId::GhoulTeam, KindId::LancetTeam};
constexpr KindId UAReinforcements[] = {KindId::UaSquad, KindId::Bradley, KindId::Stugna, KindId::Gepard, KindId::LelekaTeam};
constexpr KindId RUReinforcements[] = {KindId::Bmd4, KindId::Kornet, KindId::Verba, KindId::ZalaTeam, KindId::Msta};
constexpr std::span<const KindId> ALL_FORCES[] = {UAForces, RUForces};
constexpr std::span<const KindId> ALL_REINFORCEMENTS[] = {UAReinforcements, RUReinforcements};

} // namespace

const UnitKind& kindOf(KindId kind) { return ALL_KINDS[kind]; }
const PropKind& propKindOf(PropId prop) { return ALL_PROPS[prop]; }
const ItemKind& detailsOf(Item item) { return ALL_ITEMS[item]; }
std::span<const KindId> forcesOf(Faction faction) { return ALL_FORCES[static_cast<std::size_t>(faction)]; }
std::span<const KindId> reinforcementsOf(Faction faction) { return ALL_REINFORCEMENTS[static_cast<std::size_t>(faction)]; }

const EnumArray<Ground, std::string_view> GROUND_NAME{{{"open field", "mud", "woods", "a trench", "road", "a bridge", "water", "a building", "an obstacle"}}};

// Cost of one metre by kind of ground. 0 means no way through.
const EnumArray<Drive, EnumArray<Ground, double>> TOLL{{{
    {{{1, 1.5, 2.4, 1.6, 0.7, 0.7, 0, 0, 0}}},
    {{{1.2, 2.8, 3.5, 3, 0.5, 0.5, 0, 0, 0}}},
    {{{1, 1.5, 1.25, 1, 0.9, 0.9, 0, 0, 0}}},
    {{{1, 1, 1, 1, 1, 1, 1, 1, 1}}},
}}};

const Discovery MAN_IN_WOODS{90, 150}, VEHICLE_IN_WOODS{160, 260}, MAN_IN_TRENCH{130, 300};

const EnumArray<Shape, ShapeText> SHAPES{{{
    {"Take cover", "Spreads along a trench, or shelters behind walls and trees."},
    {"Firing line", "Side by side, so every rifle can fire forward."},
    {"Spread out", "Far apart, so one blast cannot catch everyone."},
    {"Stack up", "Tight against the sheltered side of a building."},
}}};
const EnumArray<Shape, OpenOrder> OPEN_ORDER{{{
    {{{-9, 0}, {-5.4, 1.5}, {-1.8, 0}, {1.8, 1.5}, {5.4, 0}, {9, 1.5}}},
    {{{-10, 0}, {-6, 0}, {-2, 0}, {2, 0}, {6, 0}, {10, 0}}},
    {{{-14, 2}, {-7, -7}, {-4, 7}, {4, -5}, {8, 6}, {15, -1}}},
    {{{-0.8, 2.6}, {0.8, 1.6}, {-0.8, 0.4}, {0.8, -0.6}, {-0.8, -1.8}, {0.8, -2.8}}},
}}};

const StartRows ROWS{.vehicle = 1242.5, .inf = 1287.5, .drones = 1332.5, .gun = 1367.5};

} // namespace kombat
