#include "Rules.h"

namespace kombat {

const Weapon* weaponOf(const UnitKind& kind, WeaponId id) {
    const auto weapon = std::ranges::find(kind.weapons, id, &Weapon::id);
    return weapon == kind.weapons.end() ? nullptr : &*weapon;
}

} // namespace kombat
