#include "Rules.h"

namespace kombat {
namespace {

constexpr std::size_t START_OF_WAR = 0, FIRST_SUCCESS = 2, TRUSTED = 5; // battles won when the perks come

constexpr Perk MANEUVER[] = {
    {.name = "Keep moving", .tip = "Vehicles drive 15% further each turn and are 10% harder to hit.", .from = START_OF_WAR, .branch = Branch::Vehicles, .boost = {.move = 1.15, .exposed = .9}},
    {.name = "Motor pool", .tip = "New vehicles cost 25% less.", .from = FIRST_SUCCESS, .branch = Branch::Vehicles, .price = .75},
    {.name = "Never where they aim", .tip = "Vehicles are 20% harder to hit.", .from = TRUSTED, .branch = Branch::Vehicles, .boost = {.exposed = .8}},
};
constexpr Perk DRONES[] = {
    {.name = "Full racks", .tip = "Every drone team carries one more drone.", .from = START_OF_WAR, .branch = Branch::Drones, .drones = 1},
    {.name = "Own workshop", .tip = "Drone teams cost 15% less, and so do new drones.", .from = FIRST_SUCCESS, .branch = Branch::Drones, .price = .85, .upkeep = .85},
    {.name = "Eyes everywhere", .tip = "Drones fly and see 10% further.", .from = TRUSTED, .branch = Branch::Drones, .boost = {.move = 1.1, .sight = 1.1}},
};
constexpr Perk FIRES[] = {
    {.name = "Full ammunition racks", .tip = "Howitzers carry one more round of each kind.", .from = START_OF_WAR, .branch = Branch::Guns, .boost = {.shells = 1}},
    {.name = "Observer school", .tip = "Drones see 10% further.", .from = FIRST_SUCCESS, .branch = Branch::Drones, .boost = {.sight = 1.1}},
    {.name = "Shells to spare", .tip = "Howitzers carry another round of each kind.", .from = TRUSTED, .branch = Branch::Guns, .boost = {.shells = 1}},
};
constexpr Perk ASSAULT[] = {
    {.name = "Dig, crawl, live", .tip = "Soldiers are 20% harder to hit.", .from = START_OF_WAR, .branch = Branch::Infantry, .boost = {.exposed = .8}},
    {.name = "Volunteers", .tip = "New squads and missile teams cost 40% less, and so do new soldiers for them.", .from = FIRST_SUCCESS, .branch = Branch::Infantry, .price = .6, .upkeep = .6},
    {.name = "Storm troops", .tip = "Soldiers walk 20% further each turn and hit 15% more often.", .from = TRUSTED, .branch = Branch::Infantry, .boost = {.move = 1.2, .aim = 1.15}},
};
constexpr Perk LOGISTICS[] = {
    {.name = "Good mechanics", .tip = "Repairs, new drones and parts for vehicles cost 35% less.", .from = START_OF_WAR, .upkeep = .65},
    {.name = "Bigger convoy", .tip = "Room for two more units.", .from = FIRST_SUCCESS, .room = 2},
    {.name = "Friends in Kyiv", .tip = "All new units cost 15% less.", .from = TRUSTED, .price = .85},
};

constexpr EnumArray<ProfileId, Profile> PROFILES = {{{
    {"Maneuver specialist", "Major Larysa Danylenko", "Raced rally cars, badly and very fast. Wins by being somewhere else.", KindId::Bradley, MANEUVER},
    {"Drone dominance", "Captain Maksym Hordiienko", "Built his first drone from a broken printer. Has not looked at a map from the ground since.", KindId::FpvTeam, DRONES},
    {"Fire support", "Colonel Stepan Yurchenko", "Thirty years with the guns. Speaks softly, because he hears nothing.", KindId::Bohdana, FIRES},
    {"Assault infantry", "Lieutenant Halyna Moroz", "Came up through the ranks, one trench after another. Goes in first.", KindId::Stugna, ASSAULT},
    {"Logistics", "Major Vira Onyshchenko", "Ran a freight yard in Odesa. Nothing gets lost, and nobody asks where it came from.", KindId::Stugna, LOGISTICS},
}}};

} // namespace

const Profile& profileOf(ProfileId id) { return PROFILES[id]; }

Branch branchOf(KindId id) {
    const UnitKind& kind = kindOf(id);
    if (kind.air || kind.drones) return Branch::Drones;
    if (kind.inf) return Branch::Infantry;
    return isGun(kind) ? Branch::Guns : Branch::Vehicles;
}

} // namespace kombat
