// Every list of names in the campaign on the district map, and the words they are saved under. They stand together because the
// words belong to the namespace above. New ones may be added anywhere: saved games go by the words.
#pragma once

#include <cstdint>

#include "Kombat/EnumArray.h"

namespace kombat::district {

enum class PlaceId : std::uint8_t {
    StaraVarta, LypovaHreblia, KolisnyiDvir, TryDorohy, MedovaBalka, VilkhovaStantsiia, SovynyiHai, KovalskyiBrid, DovhiSady,
    OrlynaMohyla, HirkaKrynytsia, ChornyiTerykon, NoviKuchuhury, TsehelnyiZavod, StepovaBrama, SkhidnyiVuzol
};
enum class Holder : std::uint8_t { Us, Them };
enum class Region : std::uint8_t { North, Centre, South };
enum class Weather : std::uint8_t { Clear, Fog, RainAndWind, Snow, Heat };

enum class Speciality : std::uint8_t { Rifle, MachineGun, Rockets, Medic, Drones, Engineer, Radio, Driver };
enum class Grade : std::uint8_t { Soldier, Sergeant, Lieutenant };
enum class Whereabouts : std::uint8_t { Ready, InHospital, OnLeave, Missing, Captured, WentHome, Transferred, Dead };
/** What the player's commander is best at. */
enum class School : std::uint8_t { Manoeuvre, Drones, Fires, Assault, Logistics };

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 16> KEYS<district::PlaceId> = {"staraVarta", "lypovaHreblia", "kolisnyiDvir", "tryDorohy", "medovaBalka", "vilkhovaStantsiia", "sovynyiHai", "kovalskyiBrid", "dovhiSady",
    "orlynaMohyla", "hirkaKrynytsia", "chornyiTerykon", "noviKuchuhury", "tsehelnyiZavod", "stepovaBrama", "skhidnyiVuzol"};
template <> inline constexpr std::array<std::string_view, 2> KEYS<district::Holder> = {"us", "them"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Region> = {"north", "centre", "south"};
template <> inline constexpr std::array<std::string_view, 5> KEYS<district::Weather> = {"clear", "fog", "rainAndWind", "snow", "heat"};
template <> inline constexpr std::array<std::string_view, 8> KEYS<district::Speciality> = {"rifle", "machineGun", "rockets", "medic", "drones", "engineer", "radio", "driver"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Grade> = {"soldier", "sergeant", "lieutenant"};
template <> inline constexpr std::array<std::string_view, 8> KEYS<district::Whereabouts> = {"ready", "inHospital", "onLeave", "missing", "captured", "wentHome", "transferred", "dead"};
template <> inline constexpr std::array<std::string_view, 5> KEYS<district::School> = {"manoeuvre", "drones", "fires", "assault", "logistics"};

} // namespace kombat
