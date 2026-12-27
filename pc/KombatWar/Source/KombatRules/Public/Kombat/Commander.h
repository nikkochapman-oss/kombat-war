// The computer commander. The counterpart of bf/core/ai.js.
#pragma once

#include <map>
#include <optional>

#include "Kombat/State.h"

namespace kombat {

/** Plays for whichever side has the turn, by the same orders as a player and without dice. Keep one for each battle: it remembers how far it has got with each unit. */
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

    Stage stageOf(const Battle& battle, const Unit& unit) const;

    Whose whose;
    std::map<int, Note> progress; // by unit id
};

} // namespace kombat
