// Parts that can be fitted to a vehicle. Each helps against one thing and is lost with the vehicle.
#pragma once

#include <span>
#include <string_view>

#include "Kombat/Generated/Ids.h"
#include "Kombat/Api.h"

namespace kombat {

enum class Upgrade : std::uint8_t { Netting, Screens, Bricks, Cage, Jammer };
template <> inline constexpr std::array<std::string_view, 5> KEYS<Upgrade> = {"netting", "screens", "bricks", "cage", "jammer"};

/** Which parts a vehicle has. */
using Fittings = EnumArray<Upgrade, bool>;

struct UpgradeKind {
    std::string_view name, tip;
    int price = 0;
    std::size_t from = 0; // battles won before headquarters offers it
};
KOMBATRULES_API const UpgradeKind& detailsOf(Upgrade upgrade);

} // namespace kombat
