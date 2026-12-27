// New people for the company.
#pragma once

#include "Dice.h"
#include "Kombat/District/People.h"

namespace kombat::district {

/** Somebody who is not among all those `known` so far. People written by hand come first. His id follows theirs. */
Person newcomer(std::uint32_t& rng, std::span<const Person> known);

} // namespace kombat::district
