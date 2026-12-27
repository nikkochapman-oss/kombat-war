// Kinds of unit and the weapons they carry: bf/data.js as C++. The numbers are in Private/Generated/UnitData.cpp.
#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "Kombat/Api.h"
#include "Kombat/Generated/Ids.h"

namespace kombat {

enum class Faction : std::uint8_t { UA, RU };
template <> inline constexpr std::array<std::string_view, 2> KEYS<Faction> = {"UA", "RU"};

/** The PC version adds fire in the enemy's turn, armour that stops what it was built to stop, and crews who get hurt. */
enum class RuleSet : std::uint8_t { Phone, Pc };

/** Radii of a blast in metres. */
struct Rings {
    double lethal = 0, severe = 0, light = 0;
};

/** How a soldier fires his rifle or machine gun. Every other weapon has only the first way. */
enum class FireMode : std::uint8_t { Burst, Snap, Aimed };
template <> inline constexpr std::array<std::string_view, 3> KEYS<FireMode> = {"burst", "snap", "aimed"};

/** What a weapon can do. A number that is 0 does not apply to it. */
struct Weapon {
    WeaponId id{};
    std::string_view name, shortName, tip;
    WeaponIcon icon{};
    WeaponSlot slot{};
    Need need{};
    double range = 0, min = 0;   // metres
    double acc = 0;              // chance to hit up close
    int shots = 0;               // rounds in one attack; 0 for weapons that lay smoke or fire perMan
    double perMan = 0;           // rounds for each soldier with a clear line
    double dmg = 0, pen = 0;     // hull damage, and how much armour it beats
    std::optional<Rings> blast{};
    double falloff = .45;        // share of its aim that is lost at full range
    double scatter = 0;          // metres that it lands off the mark
    int ammo = 0;                // 0 for no limit
    double setup = 0;            // metres of movement that firing takes
    int clouds = 0;              // smoke clouds
    double cloudR = 0, throwTo = 0;
    bool area = false;           // can be aimed at the ground
    bool arc = false;            // lobbed
    bool top = false;            // strikes the roof
    bool still = false;          // cannot fire after moving
    bool flat = false;           // guided: stays accurate at any range
    bool dart = false;           // kinetic: wrecks less inside thin armour
    bool airburst = false;       // bursts overhead
    bool quiet = false;          // does not give the crew away
    bool suicide = false;        // a one-way drone
    bool antiAir = false;        // made to hit drones
    bool airOnly = false;        // and hits nothing else
    int points = 0;              // action points that a soldier pays for one use
    Homing homing{};             // of a guided shell
    bool backblast = false;      // burns whoever is in the same closed place
    double drill = 1;            // share of his aim that is left to somebody who has not learned it by trade
    bool called = false;         // indirect fire, which nobody aims himself: see Fires.h
    double airAim = 0;           // share of its aim against a drone, if it is not the usual one
    FireMode mode{};
    double coverLeft = 1;        // share of the target's cover that still helps him
    int magazine = 0;            // rounds in one, or in one belt; 0 for a weapon without
    int spares = 0;              // magazines that somebody brings besides the one in the weapon
    int spends = 0;              // rounds that one use takes, of which `shots` are aimed well enough to count
    int reload = 0;              // action points for a new magazine
    double kg = 0, kgEach = 0;   // the empty weapon; one magazine, grenade, rocket or whole throwaway launcher
};

struct Armour {
    double front = 0, side = 0, rear = 0, roof = 0;
};

/** What a drone team brings. */
struct DroneLoad {
    KindId kind{};
    int count = 0;
};

/** What all units of a kind have in common. A number that is 0 does not apply to it. */
struct UnitKind {
    KindId id{};
    std::string_view name, type, description, senseNote;
    Faction faction{};
    bool inf = false, air = false;
    bool high = false;           // flies too high for anything but anti-air weapons, and corrects artillery
    bool swims = false;
    bool team = false;           // a small team with one weapon or drone, which somebody else takes over when the leader falls
    int men = 0;
    double hp = 0;
    Armour armour;
    double move = 0;             // metres in a turn
    Drive drive{};
    int seats = 0;
    double sight = 0, radar = 0; // metres; radar finds drones
    int sense = 0;               // how quickly it finds things: the base of its place in the turn order
    double eye = 0, size = 0;
    double post = 0;             // metres short of the goal where the computer stations it
    std::optional<DroneLoad> drones{};
    Link link{};                 // of a drone
    double arrives = 1;          // share of such drones that get to their target if nothing is in the way
    double camera = 0;           // how good a drone's picture is, from 0 to 1
    double kg = 0;               // of a drone that a soldier brings along
    std::span<const Weapon> weapons{};
    std::span<const std::string_view> jobs{}; // of its crew, leader first
    std::span<const Item> gear{}; // that a single soldier wears and carries
    double worth = 0;            // to the computer
    double price = 0;            // in a campaign
};

/** The phone game has numbers of its own for some of them, see tools/pc/corrections.js. */
KOMBATRULES_API const UnitKind& kindOf(KindId kind, RuleSet rules = RuleSet::Pc);

/** What any soldier can take along besides the weapons of his kind. */
KOMBATRULES_API std::span<const Weapon> armsForAnybody();

/** The weapon with this id that a kind of unit carries, or null. */
KOMBATRULES_API const Weapon* weaponOf(const UnitKind& kind, WeaponId id);

/** A skirmish is fought with these alone; a full battle adds the reinforcements. */
KOMBATRULES_API std::span<const KindId> forcesOf(Faction faction);
KOMBATRULES_API std::span<const KindId> reinforcementsOf(Faction faction);

} // namespace kombat
