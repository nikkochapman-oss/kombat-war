// Places that people have dug. A shallow scrape can be dug in the middle of a fight, over more than one turn. Trenches and
// roofed dugouts take days: the trenches of a map are part of its ground, and a plan can bring more of both.
// A dugout stops nearly everything but what comes through its entrance, which is also the only way to see and fire out.
#pragma once

#include <string_view>

#include "Kombat/Refusal.h"
#include "Kombat/State.h"

namespace kombat {

struct WorkDetails {
    std::string_view name, tip;
    double r = 0;                      // metres around its middle that it shelters
    // Shares that it stops, 0 to 1.
    double fire = 0;                   // of aimed fire. Into a dugout there is only the way through the entrance
    double fragments = 0, above = 0;   // of a blast beside it, and of one overhead or on its roof
    double roof = 0;                   // the roof falls in when something with a bigger lethal ring strikes it, metres
};
KOMBATRULES_API const WorkDetails& detailsOf(WorkKind kind);

/** The best shelter somebody would have at this place, if any. The trenches of the map count as well. */
KOMBATRULES_API std::optional<Work> workAt(const Field& field, Point at);
/** May he dig a scrape where he is? He spends all the points he has left on it, lying down. */
KOMBATRULES_API Refusal whyNoDigging(const Battle& battle, const Unit& unit);

} // namespace kombat
