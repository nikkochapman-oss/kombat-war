#include "Kombat/District/TraitNames.h"

namespace kombat::district {

int flawWeight(TraitName trait) {
    using enum TraitName;
    switch (trait) {
        case Hothead: case Reckless: case Freezes: case BurnedOut: case GlassJaw: case WeakVoice: case LooseLips: case GunShy: case TunnelVision: return 2;
        case Jumpy: case Talker: case HeavySmoker: case Superstitious: case Rusty: case LoneWolf: case BadKnees: case Homesick: case GloryHound: return 1;
        default: return 0;
    }
}

} // namespace kombat::district
