#include "Kombat/Kit.h"

#include "Rules.h"

namespace kombat {
namespace {

// ATP 3-21.18, foot marches, chapter 3 (irp.fas.org/doddir/army/atp3-21-18.pdf, read on 26 December 2026): a fighting load is about
// 30% of the body weight, 54 pounds for a soldier of 180. Every ten pounds more cost a seventh of the distance that he marches.
constexpr double FIGHTING_LOAD = 24.5, ONE_POINT_MORE = 4.5; // kilograms
constexpr int LEAST_POOL = 5;         // points that anybody has left, whatever he carries

constexpr double HANDOVER_REACH = 1.5 * CELL; // metres. Whoever is sent right up to a friend stops in the middle of a cell beside him

// Class 4 plates stop rifle bullets up to 7.62 x 54 mm LPS and are tested with three shots (DSTU 8782:2018, rarog.ua, read on
// 26 December 2026). Ours give way sooner, since nobody aims beside the last hit.
constexpr int PLATES_HOLD = 2;        // rifle bullets. One from a machine gun counts for both
constexpr double PLATE_SHARE = .25;   // of the hits. Two plates of 25 x 30 cm leave most of a man uncovered

/** One that every soldier can use as well as any other, or null. */
const Weapon* armForAnybody(WeaponId id) {
    const auto arm = std::ranges::find(armsForAnybody(), id, &Weapon::id);
    return arm == armsForAnybody().end() ? nullptr : &*arm;
}

/** A weapon that is not his own: one for anybody, or that of the first soldier who carries it by trade. */
const Weapon* anyWeapon(WeaponId id) {
    if (const Weapon* arm = armForAnybody(id)) return arm;
    for (std::size_t i = 0; i < COUNT_OF<KindId>; i++) {
        const UnitKind& kind = kindOf(static_cast<KindId>(i));
        if (const Weapon* weapon = kind.men == 1 ? weaponOf(kind, id) : nullptr) return weapon;
    }
    return nullptr;
}

} // namespace

std::vector<const Weapon*> weaponsOf(const Unit& unit) {
    std::vector<const Weapon*> weapons;
    for (const Weapon& weapon : kindOf(unit).weapons) weapons.push_back(&weapon);
    for (const WeaponId id : unit.extras) {
        if (const Weapon* weapon = anyWeapon(id)) weapons.push_back(weapon);
    }
    return weapons;
}

const Weapon* weaponOf(const Unit& unit, WeaponId id) {
    const Weapon* own = weaponOf(kindOf(unit), id);
    return own || std::ranges::find(unit.extras, id) == unit.extras.end() ? own : anyWeapon(id);
}

bool isTrainedOn(const Unit& unit, const Weapon& weapon) {
    const bool isRocketMans = unit.kind == KindId::UaRocket && weapon.id == WeaponId::Rpg; // he learned on it
    return isRocketMans || armForAnybody(weapon.id) || weaponOf(kindOf(unit), weapon.id);
}

Kit kitOf(KindId id) {
    const UnitKind& kind = kindOf(id);
    Kit kit;
    for (const Item item : kind.gear) kit.gear[item] = true;
    for (const Weapon& weapon : kind.weapons) kit.ammo[weapon.id] = weapon.magazine ? weapon.spares : weapon.ammo;
    kit.drones = kind.drones;
    return kit;
}

void equip(Unit& unit, const Kit& kit) {
    unit.gear = kit.gear;
    unit.ammo = kit.ammo;
    unit.plates = kit.gear[Item::Plates] ? PLATES_HOLD : 0;
    unit.extras = kit.extras;
    for (const Weapon* weapon : weaponsOf(unit)) unit.loaded[weapon->id] = weapon->magazine;
    unit.flies = kit.drones ? std::optional(kit.drones->kind) : std::nullopt;
    unit.drones = kit.drones ? kit.drones->count : 0;
}

// ── Weight ──

double loadOf(const Unit& unit) {
    double kilograms = unit.flies ? unit.drones * kindOf(*unit.flies).kg : 0;
    for (std::size_t i = 0; i < COUNT_OF<Item>; i++) {
        if (unit.gear.values[i]) kilograms += detailsOf(static_cast<Item>(i)).kg;
    }
    for (const Weapon* weapon : weaponsOf(unit)) kilograms += weapon->kg + (unit.loaded[weapon->id] ? weapon->kgEach : 0);
    for (std::size_t i = 0; i < COUNT_OF<WeaponId>; i++) {
        const auto id = static_cast<WeaponId>(i);
        if (unit.ammo[id] == 0) continue;
        const Weapon* own = weaponOf(kindOf(unit), id);
        const Weapon* weapon = own ? own : anyWeapon(id);
        kilograms += weapon ? unit.ammo[id] * weapon->kgEach : 0;
    }
    return kilograms;
}

double comfortableLoad(const Unit& unit) { return FIGHTING_LOAD * traitFactor(unit, &Effects::carries); }

int poolOf(const Unit& unit) {
    const double tooMuch = std::max(0.0, loadOf(unit) - comfortableLoad(unit));
    return std::max(LEAST_POOL, pointsAt(unit.skill) - static_cast<int>(tooMuch / ONE_POINT_MORE));
}

// ── Magazines ──

bool hasRounds(const Unit& unit, const Weapon& weapon) { return !weapon.magazine || unit.loaded[weapon.id] >= weapon.spends; }

int reloadCost(const Unit& unit, const Weapon& weapon) { return std::max(1, static_cast<int>(weapon.reload * traitFactor(unit, &Effects::fumbles))); }

Refusal whyNoReload(const Unit& unit, const Weapon& weapon) {
    if (!weapon.magazine || unit.loaded[weapon.id] == weapon.magazine) return Refusal::NotNow;
    if (!unit.ammo[weapon.id]) return Refusal::NoneLeft;
    if (unit.carrying) return Refusal::HandsFull;
    return canPay(unit, reloadCost(unit, weapon)) ? Refusal::Allowed : Refusal::NotEnoughTime;
}

namespace {

void changeMagazine(Unit& unit, const Weapon& weapon) {
    unit.ammo[weapon.id]--;
    unit.loaded[weapon.id] = weapon.magazine; // the few rounds that were left in the old one stay behind
    pay(unit, reloadCost(unit, weapon));
}

} // namespace

void reloadIfEmpty(Unit& unit) {
    for (const Weapon* weapon : weaponsOf(unit)) {
        if (!hasRounds(unit, *weapon) && whyNoReload(unit, *weapon) == Refusal::Allowed) changeMagazine(unit, *weapon);
    }
}

std::optional<Outcome> doReload(Battle& battle, Unit& unit, const Weapon& weapon) {
    if (battle.over || !isActive(battle, unit) || whyNoReload(unit, weapon) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::Reload{unit.id, weapon.id});
    changeMagazine(unit, weapon);
    return Outcome{{event::Reloaded{unit.id, weapon.id}}};
}

Refusal whyNoHandover(const Unit& unit, const Unit& to, WeaponId weapon) {
    if (!isSoldier(unit) || !isSoldier(to) || unit.id == to.id || unit.side != to.side || !isFighting(to)) return Refusal::NotNow;
    if (!unit.ammo[weapon]) return Refusal::NoneLeft;
    if (!canPay(unit, costOf(unit, Deed::HandOver))) return Refusal::NotEnoughTime;
    return gap(unit, to) > HANDOVER_REACH ? Refusal::TooFarAway : Refusal::Allowed;
}

std::optional<Outcome> doHandover(Battle& battle, Unit& unit, Unit& to, WeaponId weapon) {
    if (battle.over || !isActive(battle, unit) || whyNoHandover(unit, to, weapon) != Refusal::Allowed) return std::nullopt;
    battle.orders.push_back(order::HandOver{unit.id, to.id, weapon});
    pay(unit, costOf(unit, Deed::HandOver));
    unit.ammo[weapon]--;
    to.ammo[weapon]++;
    return Outcome{{event::HandedOver{unit.id, to.id, weapon}}};
}

// ── Body armour ──

bool plateStops(Battle& battle, Unit& unit, const Weapon& weapon) {
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    if (unit.plates == 0 || !bullet || bullet == SmallArm::HeavyMachineGun || random(battle.rng) >= PLATE_SHARE) return false;
    unit.plates = std::max(0, unit.plates - (bullet == SmallArm::Rifle ? 1 : PLATES_HOLD));
    return true;
}

} // namespace kombat
