// What a hit can break in a vehicle without destroying it. Only the PC version has it, and only a workshop repairs it.
#pragma once

#include <string_view>

#include "Kombat/EnumArray.h"
#include "Kombat/Api.h"

namespace kombat {

enum class Fault : std::uint8_t { Drive, Sights, Gun };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Fault> = {"drive", "sights", "gun"};
using Faults = EnumArray<Fault, bool>;

struct FaultText {
    std::string_view name, tip;
};
KOMBATRULES_API const FaultText& detailsOf(Fault fault);

} // namespace kombat
