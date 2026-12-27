// Luck in the campaign, in whole percent.
#pragma once

#include "Rules.h"

namespace kombat::district {

inline bool happens(std::uint32_t& rng, int percent) { return random(rng) * 100 < percent; }

/** A whole number from low to high, both included. */
inline int between(std::uint32_t& rng, int low, int high) { return low + static_cast<int>(random(rng) * (high - low + 1)); }

/** One of a list that is not empty. */
template <class List> const auto& pick(std::uint32_t& rng, const List& list) { return list[static_cast<std::size_t>(random(rng) * static_cast<double>(std::size(list)))]; }

/** The place in a list of whole weights that a throw lands on. */
template <class Weights> std::size_t pickByWeight(std::uint32_t& rng, const Weights& weights) {
    int all = 0;
    for (const int weight : weights) all += weight;
    int left = between(rng, 1, all);
    std::size_t at = 0;
    while (left > weights[at]) left -= weights[at++];
    return at;
}

} // namespace kombat::district
