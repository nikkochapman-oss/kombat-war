#include "Kombat/Loadout.h"

#include "Rules.h"

namespace kombat {
namespace {

/** Something that is carried in one piece and fires more than once. */
struct Arm { WeaponId id{}; };
/** What a weapon fires, or a weapon that is thrown away afterwards. */
struct Rounds { WeaponId id{}; };
/** Magazines or belts for the rifle or machine gun that he has by trade. */
struct OwnMagazines {};

struct Row {
    std::variant<Item, Arm, Rounds, OwnMagazines, KindId> what;
    int most = 1;
};

const Row& rowOf(Load load) {
    static const EnumArray<Load, Row> ROWS = {{{
        {Item::Plates},
        {OwnMagazines{}, 10},
        {Rounds{WeaponId::Frag}, 6},
        {Rounds{WeaponId::Smokeg}, 6},
        {Rounds{WeaponId::Law}, 4},
        {Rounds{WeaponId::Nlaw}, 2},
        {KindId::Fpv, 6},
        {KindId::UaRadioFpv, 6},
        {KindId::Quad, 6},
        {Arm{WeaponId::Shotgun}},
        {Item::Jammer},
        {Arm{WeaponId::Mortar60}},
        {Rounds{WeaponId::Mortar60}, 10},
        {Rounds{WeaponId::Mortar60Smoke}, 10},
    }}};
    return ROWS[load];
}

WeaponId ownWeapon(KindId who) { return kindOf(who).weapons[0].id; }

bool isExtra(const Kit& kit, WeaponId id) { return std::ranges::find(kit.extras, id) != kit.extras.end(); }

void setExtra(Kit& kit, KindId who, WeaponId id, bool isTaken) {
    std::erase(kit.extras, id);
    if (isTaken && !weaponOf(kindOf(who), id)) kit.extras.push_back(id);
}

/** What comes with a weapon unless somebody chooses otherwise. */
int usualRounds(const Weapon& weapon) { return weapon.magazine ? weapon.spares : weapon.ammo; }

template <class... Cases> struct Match : Cases... { using Cases::operator()...; };

} // namespace

LoadKind detailsOf(Load load) {
    const auto& [what, most] = rowOf(load);
    const auto ofWeapon = [&](WeaponId id) { return LoadKind{anyWeapon(id)->shortName, anyWeapon(id)->tip, most}; };
    if (load == Load::Bombs) return {"Mortar bomb", "For the 60 mm mortar. Whoever stands beside the gunner hands them to him.", most};
    if (load == Load::SmokeBombs) return {"Smoke bomb", "For the 60 mm mortar. A cloud where it falls.", most};
    return std::visit(Match{
        [&](Item item) { return LoadKind{detailsOf(item).name, detailsOf(item).tip, most}; },
        [&](Arm arm) { return ofWeapon(arm.id); },
        [&](Rounds rounds) { return ofWeapon(rounds.id); },
        [&](OwnMagazines) { return LoadKind{"Magazine or belt", "Spare ones, besides the one in his weapon.", most}; },
        [&](KindId drone) { return LoadKind{kindOf(drone).name, kindOf(drone).description, most}; },
    }, what);
}

int countOf(const Kit& kit, KindId who, Load load) {
    return std::visit(Match{
        [&](Item item) { return int{kit.gear[item]}; },
        [&](Arm arm) { return int{isExtra(kit, arm.id)}; },
        [&](Rounds rounds) { return kit.ammo[rounds.id]; },
        [&](OwnMagazines) { return kit.ammo[ownWeapon(who)]; },
        [&](KindId drone) { return kit.drones && kit.drones->kind == drone ? kit.drones->count : 0; },
    }, rowOf(load).what);
}

void pack(Kit& kit, KindId who, Load load, int wanted) {
    const auto& [what, most] = rowOf(load);
    const int count = std::clamp(wanted, 0, most);
    std::visit(Match{
        [&](Item item) { kit.gear[item] = count > 0; },
        [&](Arm arm) {
            setExtra(kit, who, arm.id, count > 0);
            kit.ammo[arm.id] = count ? usualRounds(*anyWeapon(arm.id)) : 0;
        },
        [&](Rounds rounds) {
            kit.ammo[rounds.id] = count;
            if (!anyWeapon(rounds.id)->called) setExtra(kit, who, rounds.id, count > 0);
        },
        [&](OwnMagazines) { kit.ammo[ownWeapon(who)] = count; },
        [&](KindId drone) {
            if (count) kit.drones = DroneLoad{drone, count};
            else if (countOf(kit, who, load)) kit.drones.reset();
        },
    }, what);
}

} // namespace kombat
