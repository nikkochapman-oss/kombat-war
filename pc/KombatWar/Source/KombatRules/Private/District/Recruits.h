// New people for the company.
#pragma once

#include "Dice.h"
#include "Kombat/District/People.h"

namespace kombat::district {

/** Somebody who is not among all those `known` so far. People written by hand come first. */
Person newcomer(std::uint32_t& rng, std::span<const Person> known);
/** The same, but nobody written by hand. */
Person stranger(std::uint32_t& rng, std::span<const Person> known);

} // namespace kombat::district
