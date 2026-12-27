// What the player can decide between battles.
#pragma once

#include <string_view>
#include <variant>

#include "Kombat/District/Campaign.h"

namespace kombat::district {

namespace decision {

/** Move a team over our own ground. It takes the day. */
struct March {
    std::size_t team = 0;
    PlaceId to{};
};
/** What a team does while it is not fighting. */
struct SetDuty {
    std::size_t team = 0;
    Duty duty{};
    std::optional<PlaceId> scouts{};
};
/** Put somebody in a team, or send him to headquarters. */
struct Assign {
    int person = 0;
    std::optional<std::size_t> team;
};
struct Promote {
    int person = 0;
};
/** Take in somebody we have met. */
struct Welcome {
    int person = 0;
};
/** Tell him no. */
struct TurnAway {
    int person = 0;
};
/** Name another commander, when the old one is gone or badly hurt. */
struct Appoint {
    int person = 0;
    School school{};
};
struct SendOnLeave {
    int person = 0;
};
/** Grant a transfer. He does not come back. */
struct LetGo {
    int person = 0;
};
/** Pack up and live somewhere else, before we have to. */
struct MoveHeadquarters {
    PlaceId to{};
};
/** Say goodbye to the dead. It takes the day of everybody. */
struct HoldMemorial {};
/** Ask brigade for something. */
struct Ask {
    Capability what{};
    std::optional<PlaceId> where{};    // HoldGround
};
/** Send a prisoner to brigade. It costs nothing. */
struct HandOver {
    int captive = 0;
};
/** Start an operation. Everybody of the team goes who is ready, willing and not told to stay. */
struct Launch {
    std::size_t operation = 0;         // its place in Picture::operations
    std::size_t team = 0;
    std::optional<std::size_t> support{}; // a second team, in the big battles of the first phase
    bool isNight = false;
    std::optional<int> vehicle{};
    std::vector<int> staying{};
};

} // namespace decision

using Decision = std::variant<decision::March, decision::SetDuty, decision::Assign, decision::Promote, decision::Welcome, decision::TurnAway, decision::Appoint, decision::SendOnLeave, decision::LetGo, decision::MoveHeadquarters, decision::HoldMemorial, decision::Ask, decision::HandOver, decision::Launch>;

/** Why something cannot be decided. */
enum class Objection : std::uint8_t {
    None, NotNow, NoSuchThing, NotReady, TeamHasActed, TeamIsFull, CutOff, NoWay, TooFar, NotAtFront, NobodyGoes, HasCommander, NeedsCommander, NeedsExperience, HighestGrade, IsCommander,
    NothingToMourn, AlreadyAsked, TooManyRequests, CompanyIsFull, NoSupport, VehicleBroken
};
/** In words, for the player. */
KOMBATRULES_API std::string_view describe(Objection objection);

/** Works from what the player knows, and so gives nothing away. */
KOMBATRULES_API Objection whyNot(const Picture& picture, const Decision& decision);
/** False, with nothing changed, if it is not possible. */
KOMBATRULES_API bool decide(Campaign& campaign, const Decision& decision);

} // namespace kombat::district
