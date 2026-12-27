#include "Kombat/Loadout.h"

#include "Kombat/Fires.h"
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
    std::string_view tip{}; // if that of the thing itself does not say what matters here
};

const Row& rowOf(Load load) {
    static const EnumArray<Load, Row> ROWS = {{{
        {Item::Plates},
        {OwnMagazines{}, 10, "Spare ones, besides the one in his weapon."},
        {Rounds{WeaponId::Frag}, 6},
        {Rounds{WeaponId::Smokeg}, 6},
        {Rounds{WeaponId::Law}, 4},
        {Rounds{WeaponId::Nlaw}, 2},
        {KindId::Fpv, 6, "Attacks once. No jammer stops it, but trees tear the fibre."},
        {KindId::UaRadioFpv, 6, "Attacks once. Faster than one on a fibre, but a jammer cuts it off."},
        {KindId::Quad, 6, "Carries nothing. Finds people, and helps to aim a mortar."},
        {Arm{WeaponId::Shotgun}},
        {Item::Jammer},
        {Arm{WeaponId::Mortar60}, 1, detailsOf(BatteryId::Mortar60).tip},
        {Rounds{WeaponId::Mortar60}, 10, "For the 60 mm mortar. Whoever stands beside the gunner hands them to him."},
        {Rounds{WeaponId::Mortar60Smoke}, 10, "For the 60 mm mortar. A cloud where it falls."},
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
    const auto& [what, most, tip] = rowOf(load);
    LoadKind details = std::visit(Match{
        [](Item item) { return LoadKind{detailsOf(item).name, detailsOf(item).tip}; },
        [](Arm arm) { return LoadKind{anyWeapon(arm.id)->shortName, anyWeapon(arm.id)->tip}; },
        [](Rounds rounds) { return LoadKind{anyWeapon(rounds.id)->shortName, anyWeapon(rounds.id)->tip}; },
        [](OwnMagazines) { return LoadKind{"Magazine or belt", {}}; },
        [](KindId drone) { return LoadKind{kindOf(drone).name, {}}; },
    }, what);
    if (load == Load::Bombs) details.name = "Mortar bomb"; // the shell has the name of its mortar
    if (load == Load::SmokeBombs) details.name = "Smoke bomb";
    if (!tip.empty()) details.tip = tip;
    details.most = most;
    return details;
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
    const auto& [what, most, tip] = rowOf(load);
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

bool isOfHisTrade(KindId who, Load load) {
    const auto& what = rowOf(load).what;
    if (std::holds_alternative<KindId>(what)) return kindOf(who).drones.has_value();
    const Rounds* rounds = std::get_if<Rounds>(&what);
    return !rounds || anyWeapon(rounds->id)->called || weaponOf(kindOf(who), rounds->id);
}

} // namespace kombat
