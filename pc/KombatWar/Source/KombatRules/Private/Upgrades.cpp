#include "Rules.h"

namespace kombat {
namespace {

constexpr EnumArray<Upgrade, UpgradeKind> DETAILS = {{{
    {"Camouflage netting", "Harder to spot, until the vehicle moves or fires.", 2, 0},
    {"Side screens", "Missiles and rockets do less harm to the sides.", 2, 1},
    {"Extra armour bricks", "Stronger front and sides.", 4, 2},
    {"Drone cage", "Diving drones do far less harm, but the crew sees less.", 3, 2},
    {"Jammer", "Radio-controlled drones lose their way nearby, your own as well. Fiber-optic drones do not care.", 4, 3},
}}};

constexpr double NET_SIGHT = .6, CAGE_VIEW = .88, CAGE_HARM = .45, SCREEN_HARM = .65, BRICK_ARMOUR = 8;
constexpr double BLIND = .3; // share of its sight that a vehicle loses without a commander
constexpr double SMASHED = .6; // what is left of it without the proper sights
constexpr double JAMMER_REACH = 70, JAMMED = .35;

bool bringsShapedCharge(const Weapon& weapon) { return weapon.icon == WeaponIcon::Missile || weapon.icon == WeaponIcon::Heat; }

/** Is this drone steered by radio? The others hang on a glass fiber or find the last stretch by themselves. */
bool isRadioSteered(const Unit& drone) { return drone.kind == KindId::Ghoul; }

} // namespace

const UpgradeKind& detailsOf(Upgrade upgrade) { return DETAILS[upgrade]; }

double sightOf(const Unit& unit) { return kindOf(unit).sight * unit.boost.sight * (unit.fitted[Upgrade::Cage] ? CAGE_VIEW : 1) * (1 - BLIND * troubleAt(unit, Station::Command)) * (unit.faults[Fault::Sights] ? SMASHED : 1); }

double showsAt(const Unit& unit) { return unit.fitted[Upgrade::Netting] && !unit.moved && !unit.loud ? NET_SIGHT : 1; }

double bricksOn(const Unit& unit, Plate plate) {
    const bool isCovered = plate == Plate::Front || plate == Plate::Side;
    return unit.fitted[Upgrade::Bricks] && isCovered ? BRICK_ARMOUR : 0;
}

double harmThrough(const Unit& target, const Weapon& weapon, Plate plate) {
    if (weapon.suicide) return target.fitted[Upgrade::Cage] ? CAGE_HARM : 1;
    return target.fitted[Upgrade::Screens] && plate == Plate::Side && bringsShapedCharge(weapon) ? SCREEN_HARM : 1;
}

double signalAt(const Battle& battle, const Unit& drone, Point target) {
    if (!isRadioSteered(drone)) return 1;
    const bool isJammed = std::ranges::any_of(battle.units, [&](const Unit& unit) { return unit.fitted[Upgrade::Jammer] && gap(unit, target) < JAMMER_REACH; });
    return isJammed ? JAMMED : 1;
}

} // namespace kombat
