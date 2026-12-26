// The player's own commander, chosen before the first battle. He never stands on the field: he brings one unit along, and
// makes some kinds of unit better or cheaper, more so with each step of the campaign.
#pragma once

#include <optional>
#include <span>
#include <string_view>

#include "Kombat/Generated/Ids.h"
#include "Kombat/Api.h"

namespace kombat {

enum class ProfileId : std::uint8_t { Maneuver, Drones, Fires, Assault, Logistics };
template <> inline constexpr std::array<std::string_view, 5> KEYS<ProfileId> = {"maneuver", "drones", "fires", "assault", "logistics"};

/** The arms of service that a perk can favour. */
enum class Branch : std::uint8_t { Vehicles, Infantry, Drones, Guns };
KOMBATRULES_API Branch branchOf(KindId kind);

/** What makes a unit better than others of its kind. 1 changes nothing. */
struct Boost {
    double move = 1, aim = 1, sight = 1;
    double exposed = 1; // factor on the enemy's chance to hit it
    int shells = 0;     // more rounds for each weapon that has a limit

    Boost operator*(const Boost& other) const { return {move * other.move, aim * other.aim, sight * other.sight, exposed * other.exposed, shells + other.shells}; }
};

struct Perk {
    std::string_view name, tip;
    std::size_t from = 0;           // battles won before it counts
    std::optional<Branch> branch{}; // for whom; nobody named means everyone
    Boost boost{};
    double price = 1;               // factor on what new units cost
    double upkeep = 1;              // and on repairs, new drones and parts for vehicles
    int drones = 0;                 // more of them in each team
    int room = 0;                   // more units in the army
};

struct Profile {
    std::string_view title, name, text;
    KindId brings{};                // a unit that joins the army at the start
    std::span<const Perk> perks;
};
KOMBATRULES_API const Profile& profileOf(ProfileId id);

} // namespace kombat
