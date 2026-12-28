// What the weather does in a battle. It is the same for both sides, and nothing is ever forbidden because of it: a drone can
// always fly, it only sees less and may not come back. The kinds of weather are those of the campaign, see District/Climate.h.
#pragma once

#include "Kombat/State.h"

namespace kombat {

/** Factors, so 1 changes nothing. */
struct WeatherKind {
    double view = 0;                   // metres beyond which the eye sees nothing, or 0 if the air is clear
    double through = 1;                // how much further than that thermal sights look, which vehicles have
    double thermals = 1;               // how far the crew of a vehicle sees, who look for whatever is warmer than the ground
    double picture = 1;                // how far off a drone's camera shows something
    double hearing = 1;                // how far a voice carries, or the noise of somebody hidden
    double drift = 1;                  // how much of their aim shots lose with the distance
    double arrives = 1;                // share of the attack drones that get through it
    double lost = 0;                   // chance that a drone in the air is lost in one round
    bool showsTracks = false;          // whoever has walked leaves tracks, and lying down hides nobody from a camera, because a warm body stands out
};
KOMBATRULES_API const WeatherKind& detailsOf(district::Weather weather);

/** Factors on what a metre away from the road costs. */
struct Going {
    double onFoot = 1, wheels = 1, tracks = 1;
};
KOMBATRULES_API Going goingIn(const Conditions& conditions);

/** Metres that a unit can see in this weather. */
KOMBATRULES_API double viewOf(const Field& field, const Unit& observer);

} // namespace kombat
