// The computer commander. The counterpart of bf/core/ai.js.
#pragma once

#include <array>
#include <map>
#include <optional>

#include "Kombat/State.h"

namespace kombat {

/** Where a side last saw an enemy. */
struct Sighting : Point {
    int turn = 0;
    int shots = 0;     // rounds in which he was seen to have fired
    int lastShot = 0;  // the last of them
    double nearest = MW + MH; // metres that he has been from the battle's goal at his closest
};
using Memory = std::map<int, Sighting>; // by unit id

/** What the computer wants of a unit in this turn. */
struct Wish {
    Point goal;
    double prize = 0;        // for standing at the battle's goal
    double fear = 0;         // weight of the danger there
    double standOff = 0;     // near enough to the goal, in metres
    double stride = 0;       // metres that are worth as much as one point
    double stealth = 0;      // weight of being seen, there and on the way
    double opensWithin = 0;  // metres at which he opens fire, or 0 for as far as the weapon reaches
    int order = 0;           // the lowest act first
    bool stays = false;      // does not move
    bool suppresses = false; // fires to keep heads down, so that others can move
    bool screens = false;    // throws smoke before it moves
    bool sharesGround = false; // watches what nobody else in the band does
    bool isQuiet = false;    // does not give itself away
    bool launches = true;    // sends up a drone if it has one
    bool strikes = false;    // of a drone whose team fights together: may dive now
    double strikesFor = 0;   // on what is worth so much
    bool goesHome = false;   // or lands with its pilot
};

/** How it has gone for a band so far. */
struct BandLog {
    int plannedFor = 0;      // round
    int since = 0;           // round in which its present stage began
    std::size_t stage = 0;   // see Tactics.cpp
    struct Member : Point {  // with the place where he was at first
        int id = 0;
    };
    std::vector<Member> people; // everybody it has had, the leader first
    struct Flight {          // of an attack drone
        Point quarry;        // where the people are after whom it is
        int since = 0;       // the round in which it took off
    };
    std::map<int, Flight> flights; // by the id of the pilot
    std::map<int, int> readyIn; // the round in which a pilot can launch his next attack drone, by his id
    std::vector<Point> unsearched; // places into which nobody has looked since it began to search
};

/** Plays for whichever side has the turn, by the same orders as a player and without dice. Keep one for each battle: it remembers what each side has seen and planned, and how far it has got with each unit. */
class Commander {
public:
    enum class Whose : std::uint8_t { Everyone, Allies }; // Allies: only those of the player's side that he does not control
    explicit Commander(Whose units = Whose::Everyone) : whose(units) {}

    /** Give one order for the acting group. Nothing when the group has nothing left to do, and its turn should end. */
    KOMBATRULES_API std::optional<Outcome> step(Battle& battle);

private:
    enum class Stage : std::uint8_t { Fresh, Acted, Finished };
    struct Note {
        int turn = 0;
        Stage stage = Stage::Fresh;
    };
    /** What one side knows and wants. */
    struct Mind {
        Memory memory;
        int firstContact = 0;         // round in which it first saw an enemy on the ground, or 0
        std::map<int, BandLog> logs;  // by number of the band
        std::map<int, Wish> wishes;   // by unit id, for those who fight in a band
    };

    Stage stageOf(const Battle& battle, const Unit& unit) const;

    Whose whose;
    std::map<int, Note> progress; // by unit id
    std::array<Mind, 2> minds;
};

} // namespace kombat
