#include "Kombat/Prisoners.h"

#include "Rules.h"

namespace kombat {

void giveUp(Battle& battle, Unit& unit, Action& action) {
    if (!isSoldier(unit) || unit.hasGivenUp) return;
    unit.hasGivenUp = true;
    unit.posture = Posture::Crouch;
    unit.sector.reset();
    unit.points = unit.left = 0;
    action.events.push_back(event::GaveUp{unit.id});
    guide(battle);
    checkVictory(battle);
}

} // namespace kombat
