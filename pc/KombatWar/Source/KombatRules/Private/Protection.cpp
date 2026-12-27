// What armour stops, by the rules of the PC version. Armour is rated by the bullets it was built to stop, and those never
// come through, however many are fired. The next size up sometimes does, from close by. Anything bigger than a machine gun is
// weighed against the thickness instead: Weapon::pen against UnitKind::armour. docs/PC_COMBAT.md names the sources.
#include "Rules.h"

namespace kombat {
namespace {

using enum SmallArm;

/** The biggest bullet that each side of a vehicle stops. */
struct Rating {
    SmallArm front{}, side{}, rear{}, roof{};
};

Rating ratingOf(KindId kind) {
    switch (kind) {
        case KindId::T64:
        case KindId::T90:
        case KindId::Bradley: // stops even 14.5 mm all round
        case KindId::Gepard: return {HeavyMachineGun, HeavyMachineGun, HeavyMachineGun, HeavyMachineGun}; // on the hull of a Leopard 1
        case KindId::Btr:
        case KindId::Bmd4: return {HeavyMachineGun, MachineGun, MachineGun, MachineGun};
        case KindId::Msta: return {MachineGun, MachineGun, MachineGun, MachineGun};
        case KindId::Mtlb: return {MachineGun, Rifle, Rifle, Rifle}; // 7 mm at the sides
        default: return {Rifle, Rifle, Rifle, Rifle};
    }
}

SmallArm stoppedBy(const Unit& target, Plate plate) {
    const Rating rating = ratingOf(target.kind);
    const SmallArm stops = plate == Plate::Front ? rating.front : plate == Plate::Side ? rating.side : plate == Plate::Rear ? rating.rear : rating.roof;
    return bricksOn(target, plate) > 0 ? HeavyMachineGun : stops;
}

/** One size too big goes through surely up to the first distance, and no more from the second. */
constexpr double SURE = 80, SPENT = 350;
constexpr double AT_BEST = .7; // some always hit at a bad angle, or a wheel or a box

constexpr double BULLET_RISK = .3, BURST_RISK = .25, DART_RISK = .3, SHELL_RISK = .6;

} // namespace

std::optional<SmallArm> smallArmOf(const Weapon& weapon) {
    if (weapon.icon != WeaponIcon::Mg) return std::nullopt;
    if (weapon.perMan > 0 || weapon.id == WeaponId::Ak || weapon.id == WeaponId::Shotgun) return Rifle;
    return weapon.id == WeaponId::Hmg ? HeavyMachineGun : MachineGun;
}

double pierceChance(const Weapon& weapon, const Unit& target, const Impact& impact, double distance) {
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    if (!bullet) return weapon.pen > impact.armour ? 1 : 0;
    const int excess = static_cast<int>(*bullet) - static_cast<int>(stoppedBy(target, impact.plate));
    if (excess <= 0) return 0;
    return excess > 1 ? AT_BEST : AT_BEST * std::clamp((SPENT - distance) / (SPENT - SURE), 0.0, 1.0);
}

bool splintersPierce(const Weapon& weapon, const Unit& target) { return std::min(weapon.blast->lethal, weapon.pen) > kindOf(target).armour.side; }

double crewRisk(const Weapon& weapon, const Impact& impact) {
    if (smallArmOf(weapon)) return BULLET_RISK;
    if (weapon.shots > 1) return BURST_RISK;
    return weapon.dart && impact.armour < 20 ? DART_RISK : SHELL_RISK;
}

} // namespace kombat
