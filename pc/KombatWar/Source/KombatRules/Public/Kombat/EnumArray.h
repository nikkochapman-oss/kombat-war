#pragma once

#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace kombat {

/** The id of each value of an enum in bf/data.js and bf/core/, for saved games, file names and the like. See Generated/Ids.h. */
template <class Enum> inline constexpr std::array<std::string_view, 0> KEYS = {};

template <class Enum> inline constexpr std::size_t COUNT_OF = KEYS<Enum>.size();

template <class Enum> constexpr std::string_view keyOf(Enum value) { return KEYS<Enum>[static_cast<std::size_t>(value)]; }

template <class Enum> constexpr std::optional<Enum> fromKey(std::string_view key) {
    for (std::size_t i = 0; i < COUNT_OF<Enum>; i++) {
        if (KEYS<Enum>[i] == key) return static_cast<Enum>(i);
    }
    return std::nullopt;
}

/** One value for each value of an enum. */
template <class Enum, class Value> struct EnumArray {
    std::array<Value, COUNT_OF<Enum>> values{};

    constexpr Value& operator[](Enum key) { return values[static_cast<std::size_t>(key)]; }
    constexpr const Value& operator[](Enum key) const { return values[static_cast<std::size_t>(key)]; }
    constexpr auto begin() const { return values.begin(); }
    constexpr auto end() const { return values.end(); }
};

} // namespace kombat
