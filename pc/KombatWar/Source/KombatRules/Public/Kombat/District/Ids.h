// Every list of names in the campaign on the district map, and the words they are saved under. They stand together because the
// words belong to the namespace above. New ones may be added anywhere: saved games go by the words.
#pragma once

#include <cstdint>

#include "Kombat/EnumArray.h"

namespace kombat::district {

enum class PlaceId : std::uint8_t {
    HoncharnaSloboda, LypovaHreblia, KolisnyiDvir, TryDorohy, MedovaBalka, VilkhovaStantsiia, SovynyiHai, RachyiBrid, DovhiSady,
    SokolynaMohyla, HirkaKrynytsia, ChornyiTerykon, MokriKuty, HorilyiMlyn, KozachyiZymnyk, DuboviKolodiazi
};
enum class Holder : std::uint8_t { Us, Them };
enum class Region : std::uint8_t { North, Centre, South };
enum class Weather : std::uint8_t { Clear, Fog, RainAndWind, Snow, Heat };

enum class Speciality : std::uint8_t { Rifle, MachineGun, Rockets, Medic, Drones, Engineer, Radio, Driver };
enum class Grade : std::uint8_t { Soldier, Sergeant, Lieutenant };
/** Met: he may join if the player wants him. WentAway: he did not. */
enum class Whereabouts : std::uint8_t { Met, Ready, InHospital, OnLeave, Missing, Captured, WentHome, Transferred, Dead, WentAway };
/** How two people stand to each other. */
enum class Tie : std::uint8_t { None, Trusts, DoesNotGetOn };
/** What the player's commander is best at. */
enum class School : std::uint8_t { Manoeuvre, Drones, Fires, Assault, Logistics };

enum class Phase : std::uint8_t { Armour, Drones, SmallGroups };
enum class OperationKind : std::uint8_t { Assault, Hold, Raid, Snatch, Reconnaissance, KillOrCapture, BreakOut, Rescue };
/** What has been dug at a place. A scrape is all that can be dug during a battle; the rest takes days. */
enum class Works : std::uint8_t { None, Scrapes, Trench, Dugouts };
/** What brigade orders about a place under attack: hold it whatever it costs, or hold it for a time and then get out. The player can do as he thinks right. */
enum class HoldOrder : std::uint8_t { None, AtAnyCost, ThenLeave };
/** Friendly units with a task of their own, moved by the computer. */
enum class NeighbourKind : std::uint8_t { DroneTeam, Platoon, Vehicles };
/** What the company keeps in store. Drones are frames for the pilots to fly. */
enum class Supply : std::uint8_t { Ammunition, Rpg7, M72, Javelin, HomeMadeFpv, RadioFpv, FibreFpv, Mortar60, Mortar60Rounds, Jammer };
/** Guns behind the map that fire when the player calls: 82 mm mortars or artillery. The company's own 60 mm mortar is kit. */
enum class Guns : std::uint8_t { Mortars82, Artillery };
/** What brigade can be asked for. It decides itself what to send. */
enum class Capability : std::uint8_t { Ammunition, Rockets, Drones, MortarRounds, FireSupport, Jamming, Vehicle, People, HoldGround };
enum class RequestState : std::uint8_t { Waiting, OnItsWay };
/** What a whole team earns by what it does together. WornThin is the bad one. */
enum class TeamTrait : std::uint8_t { OwnsTheNight, Ghosts, BridgeHolders, DroneHunters, NobodyLeftBehind, WornThin };
/** What a team does when it is not in a battle. */
enum class Duty : std::uint8_t { Hold, Rest, Scout };
/** Who says so. */
enum class Source : std::uint8_t { Locals, Brigade, Drones, Scouts, HighGround, Prisoner, Battle };
/** How strong an enemy seems. */
enum class Strength : std::uint8_t { Weak, Held, Strong, Massed };
enum class When : std::uint8_t { Soon, InAFewDays, Later };
enum class PrisonerRank : std::uint8_t { Conscript, Soldier, Sergeant, Officer };
enum class PrisonerRole : std::uint8_t { Rifle, DronePilot, Gunner, Staff };
/** What he does when he is asked. The player finds out by asking. */
enum class PrisonerNature : std::uint8_t { Frightened, Tired, Silent, Liar };
/** What our side does most, once the one who commands over there has seen through it. */
enum class Habit : std::uint8_t { None, NightAttacks, Raids, Assaults, Stands };
/** How close the player lets a war reporter get. From the back there is no story, and close by he can be hit. */
enum class Closeness : std::uint8_t { Back, Near, Front };
/** What became of the important man. */
enum class TargetFate : std::uint8_t { NotThere, GotAway, Killed, Captured };
/** What happened overnight. */
enum class NewsKind : std::uint8_t { PlaceLost, AlliesHeld, AlliesShelled, TeamFellBack, AlliesArrived, Delivered, FlownIn, ShotDown, GunsPromised, VehicleArrived, RequestRefused, PromiseBroken, VolunteersCame, Joined, CameBack, FoundDead, FoundCaptured, Exchanged, Talked, SaidNothing, KnewNothing, ShutUp, Learned, TeamEarned, TeamLost, TookMemento, HeadquartersMoved, PhaseBegan, LastOperation, HeardRival, ReporterCame, StoryOfPraise, StoryOfSympathy, NoStory, ReporterHurt };
enum class FrontEnd : std::uint8_t { Holds, FightingRetreat };
/** What brigade thinks of the company in the end. */
enum class Opinion : std::uint8_t { Trusted, Respected, Doubted, WrittenOff };
/** What a team can be known for. */
enum class Fame : std::uint8_t { NightFighters, GroundHolders, Stormers, Raiders, Watchers, ManHunters, GoodNeighbours, NobodyLeftBehind, PaidInBlood, KeptTheirHeadsDown };

} // namespace kombat::district

namespace kombat {

template <> inline constexpr std::array<std::string_view, 16> KEYS<district::PlaceId> = {"honcharnaSloboda", "lypovaHreblia", "kolisnyiDvir", "tryDorohy", "medovaBalka", "vilkhovaStantsiia", "sovynyiHai", "rachyiBrid", "dovhiSady",
    "sokolynaMohyla", "hirkaKrynytsia", "chornyiTerykon", "mokriKuty", "horilyiMlyn", "kozachyiZymnyk", "duboviKolodiazi"};
template <> inline constexpr std::array<std::string_view, 2> KEYS<district::Holder> = {"us", "them"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Region> = {"north", "centre", "south"};
template <> inline constexpr std::array<std::string_view, 5> KEYS<district::Weather> = {"clear", "fog", "rainAndWind", "snow", "heat"};
template <> inline constexpr std::array<std::string_view, 8> KEYS<district::Speciality> = {"rifle", "machineGun", "rockets", "medic", "drones", "engineer", "radio", "driver"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Grade> = {"soldier", "sergeant", "lieutenant"};
template <> inline constexpr std::array<std::string_view, 10> KEYS<district::Whereabouts> = {"met", "ready", "inHospital", "onLeave", "missing", "captured", "wentHome", "transferred", "dead", "wentAway"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Tie> = {"none", "trusts", "doesNotGetOn"};
template <> inline constexpr std::array<std::string_view, 5> KEYS<district::School> = {"manoeuvre", "drones", "fires", "assault", "logistics"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Phase> = {"armour", "drones", "smallGroups"};
template <> inline constexpr std::array<std::string_view, 8> KEYS<district::OperationKind> = {"assault", "hold", "raid", "snatch", "reconnaissance", "killOrCapture", "breakOut", "rescue"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::Works> = {"none", "scrapes", "trench", "dugouts"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::HoldOrder> = {"none", "atAnyCost", "thenLeave"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::NeighbourKind> = {"droneTeam", "platoon", "vehicles"};
template <> inline constexpr std::array<std::string_view, 10> KEYS<district::Supply> = {"ammunition", "rpg7", "m72", "javelin", "homeMadeFpv", "radioFpv", "fibreFpv", "mortar60", "mortar60Rounds", "jammer"};
template <> inline constexpr std::array<std::string_view, 2> KEYS<district::Guns> = {"mortars82", "artillery"};
template <> inline constexpr std::array<std::string_view, 9> KEYS<district::Capability> = {"ammunition", "rockets", "drones", "mortarRounds", "fireSupport", "jamming", "vehicle", "people", "holdGround"};
template <> inline constexpr std::array<std::string_view, 2> KEYS<district::RequestState> = {"waiting", "onItsWay"};
template <> inline constexpr std::array<std::string_view, 6> KEYS<district::TeamTrait> = {"ownsTheNight", "ghosts", "bridgeHolders", "droneHunters", "nobodyLeftBehind", "wornThin"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Duty> = {"hold", "rest", "scout"};
template <> inline constexpr std::array<std::string_view, 7> KEYS<district::Source> = {"locals", "brigade", "drones", "scouts", "highGround", "prisoner", "battle"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::Strength> = {"weak", "held", "strong", "massed"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::When> = {"soon", "inAFewDays", "later"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::PrisonerRank> = {"conscript", "soldier", "sergeant", "officer"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::PrisonerRole> = {"rifle", "dronePilot", "gunner", "staff"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::PrisonerNature> = {"frightened", "tired", "silent", "liar"};
template <> inline constexpr std::array<std::string_view, 5> KEYS<district::Habit> = {"none", "nightAttacks", "raids", "assaults", "stands"};
template <> inline constexpr std::array<std::string_view, 3> KEYS<district::Closeness> = {"back", "near", "front"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::TargetFate> = {"notThere", "gotAway", "killed", "captured"};
template <> inline constexpr std::array<std::string_view, 35> KEYS<district::NewsKind> = {"placeLost", "alliesHeld", "alliesShelled", "teamFellBack", "alliesArrived", "delivered", "flownIn", "shotDown", "gunsPromised", "vehicleArrived", "requestRefused", "promiseBroken", "volunteersCame", "joined", "cameBack", "foundDead", "foundCaptured", "exchanged", "talked", "saidNothing", "knewNothing", "shutUp", "learned", "teamEarned", "teamLost", "tookMemento", "headquartersMoved", "phaseBegan", "lastOperation", "heardRival", "reporterCame", "storyOfPraise", "storyOfSympathy", "noStory", "reporterHurt"};
template <> inline constexpr std::array<std::string_view, 2> KEYS<district::FrontEnd> = {"holds", "fightingRetreat"};
template <> inline constexpr std::array<std::string_view, 4> KEYS<district::Opinion> = {"trusted", "respected", "doubted", "writtenOff"};
template <> inline constexpr std::array<std::string_view, 10> KEYS<district::Fame> = {"nightFighters", "groundHolders", "stormers", "raiders", "watchers", "manHunters", "goodNeighbours", "nobodyLeftBehind", "paidInBlood", "keptTheirHeadsDown"};

} // namespace kombat
