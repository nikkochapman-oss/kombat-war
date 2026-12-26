// The people who man the units. The counterpart of bf/core/crews.js.
#pragma once

#include <span>
#include <string_view>

#include "Kombat/Refusal.h"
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

/** What somebody in a vehicle does. */
enum class Station : std::uint8_t { Command, Gun, Load, Drive };
/** How far whoever does this job is from doing it properly: 0 for a healthy man in his own seat, 1 if nobody is left to do it. */
KOMBATRULES_API double troubleAt(const Unit& unit, Station station);
KOMBATRULES_API bool isManned(const Unit& unit, Station station);
/** May two of a crew change places? It takes the whole turn. */
KOMBATRULES_API Refusal whyNoSwap(const Unit& unit, std::size_t from, std::size_t to);

/** Metres a unit can move in a turn. */
KOMBATRULES_API double moveOf(const Unit& unit);

} // namespace kombat
