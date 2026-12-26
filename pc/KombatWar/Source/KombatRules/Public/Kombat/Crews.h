// The people who man the units. The counterpart of bf/core/crews.js.
#pragma once

#include <span>
#include <string_view>

#include "Kombat/State.h"

namespace kombat {

struct TraitText {
    std::string_view name, tip;
};
KOMBATRULES_API extern const EnumArray<Trait, TraitText> TRAITS;

/** The first leader of some kinds of unit has a story. */
struct Hero {
    Faction faction{};
    KindId kind{};
    std::string_view name;
    Trait trait{};
    std::string_view bio;
};
KOMBATRULES_API std::span<const Hero> heroes();
KOMBATRULES_API const Hero* heroOf(std::string_view name);
/** Viktor Sorokin, who commands the enemy's first T-90 until he is killed. */
KOMBATRULES_API const Hero& hunter();

/** Metres a unit can move in a turn. */
KOMBATRULES_API double moveOf(const Unit& unit);

} // namespace kombat
