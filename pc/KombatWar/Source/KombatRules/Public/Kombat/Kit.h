// What a soldier carries, and what it does to him. Every weight is a real one, see tools/pc/soldiers.js.
//
// Up to the weight of a fighting load he feels nothing of it. Everything beyond that costs him action points. Rifles and machine
// guns fire from magazines or belts that run out: Unit::loaded holds the rounds in the weapon, and Unit::ammo the magazines he has
// left. For other weapons Unit::ammo counts the pieces, as ever.
#pragma once

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

struct ItemKind {
    std::string_view name, tip;
    double kg = 0;
};
KOMBATRULES_API const ItemKind& detailsOf(Item item);

/** Everything that he can fire: the weapons of his kind and whatever else he has taken along. */
KOMBATRULES_API std::vector<const Weapon*> weaponsOf(const Unit& unit);
/** What it is in the hands of somebody who does not have it by trade: one for anybody, or that of the first soldier who has. Null for weapons that nobody can carry. */
KOMBATRULES_API const Weapon* anyWeapon(WeaponId id);
/** One of them, or null. */
KOMBATRULES_API const Weapon* weaponOf(const Unit& unit, WeaponId id);
/** Is it a weapon of his trade, or one that takes no training? With any other he aims worse. */
KOMBATRULES_API bool isTrainedOn(const Unit& unit, const Weapon& weapon);

/** What somebody of this kind carries when nobody has chosen anything else for him. */
KOMBATRULES_API Kit kitOf(KindId kind);

/** Kilograms on his back now. It gets less with every magazine. */
KOMBATRULES_API double loadOf(const Unit& unit);
/** Kilograms that he carries without feeling it. */
KOMBATRULES_API double comfortableLoad(const Unit& unit);
/** Action points that he has each turn under this load. */
KOMBATRULES_API int poolOf(const Unit& unit);

/** May he change the magazine or the belt? It happens by itself at the start of his turn when there is too little left for a burst. */
KOMBATRULES_API Refusal whyNoReload(const Unit& unit, const Weapon& weapon);
KOMBATRULES_API int reloadCost(const Unit& unit, const Weapon& weapon);
/** May he hand somebody a magazine, a grenade or whatever else this weapon fires? */
KOMBATRULES_API Refusal whyNoHandover(const Unit& unit, const Unit& to, WeaponId weapon);

} // namespace kombat
