// Written by tools/export-rules.js from bf/data.js and bf/core/. Do not edit: change those and run it again.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "Kombat/EnumArray.h"

namespace kombat {

/** Kinds of unit, the keys of KINDS. */
enum class KindId : std::uint8_t { T64, T90, Btr, Mtlb, Bohdana, Fpv, Ghoul, Lancet, Bradley, Bmd4, Gepard, Msta, Leleka, Zala, Stugna, Kornet, Verba, UaSquad, RuSquad, FpvTeam, GhoulTeam, LancetTeam, LelekaTeam, ZalaTeam, UaLeader, UaRifle, UaGunner, UaRocket, UaMedic, UaPilot, RuRifle, RuGunner, RuRocket, Quad, UaRadioFpv };
template <> inline constexpr std::array<std::string_view, 35> KEYS<KindId> = {"t64", "t90", "btr", "mtlb", "bohdana", "fpv", "ghoul", "lancet", "bradley", "bmd4", "gepard", "msta", "leleka", "zala", "stugna", "kornet", "verba", "uaSquad", "ruSquad", "fpvTeam", "ghoulTeam", "lancetTeam", "lelekaTeam", "zalaTeam", "uaLeader", "uaRifle", "uaGunner", "uaRocket", "uaMedic", "uaPilot", "ruRifle", "ruGunner", "ruRocket", "quad", "uaRadioFpv"};

/** Weapons. Different kinds of unit can carry one with the same id and other numbers. */
enum class WeaponId : std::uint8_t { Ap, Heat, He, Atgm, Coax, Hmg, Smoke, Pkt, He155, Excal, Smoke155, Dive, Tow, He100, Arkan, Flak, He152, Krasnopol, Stugna, StugnaHe, Rifle, Kornet, KornetTb, Verba, Nlaw, Frag, Smokeg, Rpg, Ak, Law, Pk, Shotgun, Mortar60, Mortar60Smoke, Mortars82, Mortars82Smoke, Howitzers155, Howitzers155Smoke };
template <> inline constexpr std::array<std::string_view, 38> KEYS<WeaponId> = {"ap", "heat", "he", "atgm", "coax", "hmg", "smoke", "pkt", "he155", "excal", "smoke155", "dive", "tow", "he100", "arkan", "flak", "he152", "krasnopol", "stugna", "stugnaHe", "rifle", "kornet", "kornetTb", "verba", "nlaw", "frag", "smokeg", "rpg", "ak", "law", "pk", "shotgun", "mortar60", "mortar60Smoke", "mortars82", "mortars82Smoke", "howitzers155", "howitzers155Smoke"};

/** What sort of weapon it is. */
enum class WeaponIcon : std::uint8_t { Ap, Heat, He, Missile, Mg, Smoke };
template <> inline constexpr std::array<std::string_view, 6> KEYS<WeaponIcon> = {"ap", "heat", "he", "missile", "mg", "smoke"};

/** What a shot uses up: the action or the bonus action. */
enum class WeaponSlot : std::uint8_t { Main, Bonus };
template <> inline constexpr std::array<std::string_view, 2> KEYS<WeaponSlot> = {"main", "bonus"};

/** Los: the unit must have a clear line to the target. Spot: anyone on its side must see it. */
enum class Need : std::uint8_t { Los, Spot, Any };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Need> = {"los", "spot", "any"};

/** Ways of moving. */
enum class Drive : std::uint8_t { Track, Wheel, Foot, Air };
template <> inline constexpr std::array<std::string_view, 4> KEYS<Drive> = {"track", "wheel", "foot", "air"};

/** Kinds of ground, G in map.js. */
enum class Ground : std::uint8_t { Field, Mud, Woods, Trench, Road, Bridge, Water, House, Obstacle };
template <> inline constexpr std::array<std::string_view, 9> KEYS<Ground> = {"FIELD", "MUD", "WOODS", "TRENCH", "ROAD", "BRIDGE", "WATER", "HOUSE", "OBSTACLE"};

/** Things that lie about on the maps. */
enum class PropId : std::uint8_t { Car, Bus, Wreck, Tractor, Sandbags, Blocks, Hedgehog, Logs, Bales, Barrels, Crates, Rubble, Cart, Well, Crater };
template <> inline constexpr std::array<std::string_view, 15> KEYS<PropId> = {"car", "bus", "wreck", "tractor", "sandbags", "blocks", "hedgehog", "logs", "bales", "barrels", "crates", "rubble", "cart", "well", "crater"};

/** What the leader of a crew is good at. */
enum class Trait : std::uint8_t { Eyes, Aim, Legs, Calm, Out };
template <> inline constexpr std::array<std::string_view, 5> KEYS<Trait> = {"eyes", "aim", "legs", "calm", "out"};

/** What steers a drone. Without one it finds the last stretch by itself. */
enum class Link : std::uint8_t { None, Radio, Fibre };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Link> = {"none", "radio", "fibre"};

/** What a guided shell needs on its way. */
enum class Homing : std::uint8_t { None, Satellite, Laser };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Homing> = {"none", "satellite", "laser"};

/** Mortars and guns that are called, see tools/pc/fires.js. */
enum class BatteryId : std::uint8_t { Mortar60, Mortars82, Howitzers155 };
template <> inline constexpr std::array<std::string_view, 3> KEYS<BatteryId> = {"mortar60", "mortars82", "howitzers155"};

/** How the men of a squad arrange themselves. */
enum class Shape : std::uint8_t { Cover, Line, Spread, Stack };
template <> inline constexpr std::array<std::string_view, 4> KEYS<Shape> = {"cover", "line", "spread", "stack"};

/** The battlefields. */
enum class MapId : std::uint8_t { River, Village, Treelines, Town, Mine };
template <> inline constexpr std::array<std::string_view, 5> KEYS<MapId> = {"river", "village", "treelines", "town", "mine"};

/** What a single soldier wears and carries besides his weapons. */
enum class Item : std::uint8_t { Helmet, Vest, Plates, Jammer, Radio };
template <> inline constexpr std::array<std::string_view, 5> KEYS<Item> = {"helmet", "vest", "plates", "jammer", "radio"};

} // namespace kombat
