// Orders go in, events come out. Orders are plain data: the ones a battle has carried out are enough to play it again.
#pragma once

#include <optional>
#include <string>
#include <variant>
#include <vector>

#include "Kombat/Faults.h"
#include "Kombat/Kinds.h"
#include "Kombat/Map.h"
#include "Kombat/Traits.h"

namespace kombat {

enum class Posture : std::uint8_t { Stand, Crouch, Prone };
template <> inline constexpr std::array<std::string_view, 3> KEYS<Posture> = {"stand", "crouch", "prone"};

/** What the player tells his allies to do. */
struct Call {
    enum Kind : std::uint8_t { Hold, Push, Follow };
    Kind kind{};
    Point at;
};

/** What a player or the computer can order. `unit` and `carrier` are ids of units. */
namespace order {
struct Setup {};                                                       // opens the set-up phase, only as the very first order
struct Place { int unit = 0; Point at; };                              // puts a unit somewhere in the starting area
struct Begin {};                                                       // ends the set-up phase
struct Move { int unit = 0; Point to; std::optional<Shape> shape{}; };
struct Form { int unit = 0; Shape shape{}; std::optional<double> face{}; };
struct Board { int unit = 0; int carrier = 0; };
struct Unload { int carrier = 0; Point at; };
struct Launch { int team = 0; };                                       // a drone team sends up its next drone
struct Recall { int drone = 0; };                                      // a drone flies home
struct Fire { int unit = 0; WeaponId weapon{}; std::variant<int, Point> target; FireMode mode{}; }; // at a unit or at the ground
struct Sector { int unit = 0; WeaponId weapon{}; Point at; bool isFinal = false; }; // covers the ground in that direction, or lays a final protective line
struct HoldFire { int unit = 0; bool on = true; };                     // no snap shots, or snap shots again
struct Swap { int unit = 0; std::size_t from = 0, to = 0; };           // two of a vehicle's crew change places: numbers of jobs
struct Pose { int unit = 0; Posture posture{}; };                      // stand, crouch or lie down
struct Suppress { int unit = 0; WeaponId weapon{}; kombat::Point at; }; // keeps heads down around a place
struct Treat { int unit = 0; int casualty = 0; };
struct Lift { int unit = 0; int casualty = 0; };                       // carries a casualty from now on
struct SetDown { int unit = 0; };
struct Capture { int unit = 0; int prisoner = 0; };                    // looks after somebody who has given up, and leads him along from now on
struct PassOn { int unit = 0; int prisoner = 0; int to = 0; };         // hands him to somebody else
struct LeaveBe { int unit = 0; };                                      // looks after his prisoners no longer. They stay where they are
struct GetIn { int unit = 0; int vehicle = 0; std::optional<std::size_t> job{}; }; // into a vehicle that belongs to nobody. Without a job he rides along
struct GetOut { int vehicle = 0; int rider = 0; Point at; };
struct TellAllies { int unit = 0; };                                   // that the vehicle over there is ours now
struct Establish { int unit = 0; };                                    // sets up a collection point for casualties where he stands
struct Dig { int unit = 0; };                                          // a scrape where he is, with all the points he has left
struct Reload { int unit = 0; WeaponId weapon{}; };
struct HandOver { int unit = 0; int to = 0; WeaponId weapon{}; };       // one magazine, or whatever that weapon fires
struct Jam { int unit = 0; bool on = true; };                          // switches a portable jammer on or off
struct CallFire { int unit = 0; BatteryId battery{}; bool isSmoke = false; Point at; bool isConfirmed = false; }; // isConfirmed: although people of his own are close to it
struct CeaseFire { int unit = 0; };                                    // ends all fire that he has called
struct CallBack { int unit = 0; int soldier = 0; };                    // a leader spends his turn on somebody who is off the leash
struct Call { kombat::Call call; };                                    // to the allies
struct End {};                                                         // ends the acting group's turn
struct Retreat {};                                                     // campaign only. With single soldiers it ends nothing: from now on whoever gets to a way out is gone, see Leaving.h
} // namespace order

using Order = std::variant<order::Setup, order::Place, order::Begin, order::Move, order::Form, order::Board, order::Unload, order::Launch, order::Recall, order::Fire, order::Sector, order::HoldFire, order::Swap, order::Pose, order::Suppress, order::Treat, order::Lift, order::SetDown, order::Capture, order::PassOn, order::LeaveBe, order::GetIn, order::GetOut, order::TellAllies, order::Establish, order::Dig, order::Reload, order::HandOver, order::Jam, order::CallFire, order::CeaseFire, order::CallBack, order::Call, order::End, order::Retreat>;

/** What happened, for a view to show in this order. `unit`, `carrier`, `drone` and `team` are ids of units. */
namespace event {
struct Moved { int unit = 0; std::vector<Point> path; };
enum class Note : std::uint8_t { WayBlocked, Contact, Bounced, Missed, Strayed }; // Strayed: a wounded driver ended up somewhere else
struct Said { Note note{}; int unit = 0; Point at; };                  // over a unit, or at a point if `unit` is 0
struct Shot {
    int unit = 0;
    KindId kind{};
    WeaponId weapon{};
    WeaponIcon icon{};
    Point from, at;                                                    // `at`: where it landed
    bool hit = false;
    std::optional<std::size_t> by{};                                   // number of the soldier who fires
    bool reaction = false;                                             // fired in the enemy's turn
    bool fromSector = false;                                           // and because somebody moved in the shooter's sector of fire
    bool atDrone = false, quick = false, arc = false, suicide = false, shotDown = false, astray = false; // quick: one of a burst; astray: a drone that lost its link or its way
};
struct Smoke { int unit = 0; Point from, at; double r = 0; bool arc = false; };
struct Blast { Point at; Rings rings; bool air = false; };
struct Hurt { int unit = 0; double amount = 0; Point at; };
struct Down { int unit = 0; std::size_t man = 0; std::string name; };
struct CrewHit { int unit = 0; std::size_t man = 0; std::string name; std::string_view job; bool isDead = false, isSerious = false; }; // somebody inside a vehicle
struct Broken { int unit = 0; Fault fault{}; };
struct Exploded { int unit = 0; KindId kind{}; Point at; };            // its ammunition has gone off; Dead follows
struct Abandoned { int unit = 0; KindId kind{}; int side = 0; Point at; }; // a frightened crew has run from its vehicle
struct Swapped { int unit = 0; };
struct Covering { int unit = 0; };                                     // has been given a sector of fire
struct Posed { int unit = 0; };
struct Grazed { int unit = 0; };                                       // a light wound
struct Suppressed { int unit = 0; WeaponId weapon{}; Point at; };      // has fired to keep heads down there
/** What happens to a casualty, and by whom. */
struct Aid {
    enum Kind : std::uint8_t { Down, Treated, Failed, Lifted, SetDown, Collected, Safe, Died }; // Collected: at a forward collection point
    Kind kind{};
    int casualty = 0, by = 0;
    Point at;
    std::string name;
};
struct Established { int unit = 0; Point at; };                        // a collection point
struct Overrun { Point at; };                                          // and it is lost
struct Dead { int unit = 0; KindId kind{}; int side = 0; Point at; bool adrift = false, wasSeen = false; }; // adrift: a drone whose pilots fell; wasSeen: the other side saw it fall at this place, even if it never saw it before
struct Crew { Point at; int side = 0; std::vector<std::string> out, lost; }; // who got out of a destroyed vehicle
struct Launched { int drone = 0, team = 0; };
struct Recalled { int drone = 0, team = 0; };
struct Formed { int unit = 0; };
struct Boarded { int unit = 0, carrier = 0; };
struct Unloaded { int unit = 0, carrier = 0; Point at; };
struct Bailed { int unit = 0, side = 0; Point at; int men = 0; };      // men of a squad who got out of its destroyed vehicle
struct Surrendered { int unit = 0; KindId kind{}; int side = 0; Point at; int men = 0; }; // a squad of poor troops has had enough
struct Reacted { int unit = 0; Instinct instinct{}; };                 // what a soldier did by himself when he came under fire
struct OffTheLeash { int unit = 0; int turns = 0; };                   // he has lost somebody, and nobody can hold him for so many turns
struct CalledBack { int unit = 0; int by = 0; int turns = 0; };        // turns: that he will still be off the leash
struct Dug { int unit = 0; Point at; bool isDone = false; };
struct Collapsed { Point at; };                                        // the roof of a dugout has fallen in
struct Reloaded { int unit = 0; WeaponId weapon{}; };
struct HandedOver { int unit = 0; int to = 0; WeaponId weapon{}; };
struct Stopped { int unit = 0; };                                      // his body armour has stopped a bullet
struct Jamming { int unit = 0; bool on = true; };
struct FireCalled { int unit = 0, observer = 0; BatteryId battery{}; Point at; int rounds = 0; }; // rounds: of the battle until it falls
struct DangerClose { int unit = 0; BatteryId battery{}; Point at; std::vector<int> inside; }; // nothing has happened yet: his own people are this close
struct Incoming { BatteryId battery{}; Point at; };                    // the rounds that were meant for this place fall now
struct GaveUp { int unit = 0; };                                       // a soldier has put his hands up
struct Captured { int unit = 0; int by = 0; };                         // `unit` is the prisoner, here and below
struct PassedOn { int unit = 0; int by = 0, to = 0; };
struct HandedIn { int unit = 0; int by = 0; };                         // at a collection point
struct Fetched { int unit = 0; Point at; };                            // nobody looked after him, and his own people have taken him away
struct GotIn { int unit = 0; int vehicle = 0; std::optional<std::size_t> job{}; };
struct GotOut { int unit = 0; int vehicle = 0; Point at; };
struct AlliesTold { int unit = 0; };
struct HitAsWritten { int unit = 0, by = 0; Point from, at; };         // the one scripted hit: the camera can stay on him. What happens to him follows. `by`: an enemy whom nobody has seen until now
struct Arrived { std::vector<int> units; };                            // a wave of enemies has come onto the field
struct Round {};                                                       // a new round began
} // namespace event

using Event = std::variant<event::Moved, event::Said, event::Shot, event::Smoke, event::Blast, event::Hurt, event::Down, event::CrewHit, event::Broken, event::Exploded, event::Abandoned, event::Swapped, event::Covering, event::Posed, event::Grazed, event::Suppressed, event::Aid, event::Established, event::Overrun, event::Dead, event::Crew, event::Launched, event::Recalled, event::Formed, event::Boarded, event::Unloaded, event::Bailed, event::Surrendered, event::Reacted, event::OffTheLeash, event::CalledBack, event::Dug, event::Collapsed, event::Reloaded, event::HandedOver, event::Stopped, event::Jamming, event::FireCalled, event::DangerClose, event::Incoming, event::GaveUp, event::Captured, event::PassedOn, event::HandedIn, event::Fetched, event::GotIn, event::GotOut, event::AlliesTold, event::HitAsWritten, event::Arrived, event::Round>;

/** What an order brought about. */
struct Outcome {
    std::vector<Event> events;
    bool revealed = false; // it uncovered an enemy, so a player should not be able to take it back
};

} // namespace kombat
