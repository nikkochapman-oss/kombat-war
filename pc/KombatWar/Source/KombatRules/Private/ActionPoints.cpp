#include "Kombat/ActionPoints.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr std::array<int, 6> POOLS = {8, 9, 10, 11, 12, 14}; // by rank, from conscripts to the elite
constexpr double WHOLE_WALK = 8;                              // points that the metres of UnitKind::move take
constexpr double ROUNDING = 1e-6;

constexpr int SNAP_POINTS = 3, AIMED_POINTS = 7;
constexpr double SNAP_AIM = .75, STEADY_AIM = 2, STEADY_FALLOFF = .6;

} // namespace

bool usesPoints(const Unit& unit) { return isSoldier(unit); }
int pointsAt(int skill) { return POOLS.at(static_cast<std::size_t>(skill - CONSCRIPT)); }
double strideOf(const Unit& unit) { return moveOf(unit) / WHOLE_WALK; }

// ── Ways to fire ──

const FireModeText& detailsOf(FireMode mode) {
    static constexpr EnumArray<FireMode, FireModeText> TEXTS = {{{
        {"Burst", "The usual way. Best against somebody in the open, and it keeps heads down."},
        {"Snap shot", "Quick and cheap, less accurate."},
        {"Aimed shot", "One round with care. Best far away, and against somebody behind cover."},
    }}};
    return TEXTS[mode];
}

bool hasMode(const Weapon& weapon, FireMode mode) {
    const std::optional<SmallArm> bullet = smallArmOf(weapon);
    if (weapon.points <= SNAP_POINTS) return mode == FireMode::Burst; // nothing is quicker than that, so nobody would choose it
    return mode == FireMode::Burst || (bullet && (mode == FireMode::Snap || bullet == SmallArm::Rifle));
}

Weapon inMode(const Weapon& weapon, FireMode mode) {
    Weapon changed = weapon;
    changed.mode = mode;
    if (mode == FireMode::Snap) {
        changed.points = SNAP_POINTS;
        changed.shots = (weapon.shots + 1) / 2;
        changed.spends = (weapon.spends + 1) / 2;
        changed.acc *= SNAP_AIM;
    } else if (mode == FireMode::Aimed) {
        changed.points = AIMED_POINTS;
        changed.shots = changed.spends = 1;
        changed.acc *= STEADY_AIM;
        changed.falloff *= STEADY_FALLOFF;
        changed.coverLeft = .5; // he waits until something shows
    }
    return changed;
}

// ── Paying ──

int costOf(const Unit& unit, Deed deed) {
    switch (deed) {
        case Deed::Pose: return 1;
        case Deed::Treat: return isMedic(unit) || has(unit, SoldierTrait::Tourniquet) ? 4 : 6;
        case Deed::Lift: return has(unit, SoldierTrait::DragHim) ? 1 : 3;
        case Deed::Launch: return 6;
        case Deed::Establish: return isMedic(unit) ? 6 : 8;
        case Deed::HandOver: return 2;
        case Deed::Jam: return 1;
        case Deed::Capture: return 4; // he searches him first
        case Deed::PassOn: return 1;
        case Deed::GetIn: return 3;
        case Deed::Tell: return 2;
    }
    return 0;
}

bool canPay(const Unit& unit, double points) { return unit.points + ROUNDING >= points; }

void settle(Unit& unit) {
    if (usesPoints(unit)) unit.left = unit.waits ? 0 : unit.points * strideOf(unit);
}

void pay(Unit& unit, double points) {
    unit.points = std::max(0.0, unit.points - points);
    settle(unit);
}

double pointsFor(const Unit& unit, double metres) { return usesPoints(unit) && unit.left > 0 ? unit.points * std::min(1.0, metres / unit.left) : 0; }

void spendMetres(Unit& unit, double metres) {
    if (usesPoints(unit) && unit.left > 0) return pay(unit, pointsFor(unit, metres));
    unit.left = std::max(0.0, unit.left - metres);
}

Refusal whyNoTime(const Unit& unit, const Weapon& weapon) {
    if (usesPoints(unit)) return canPay(unit, weapon.points) ? Refusal::Allowed : Refusal::NotEnoughTime;
    if (weapon.slot == WeaponSlot::Main && !unit.main) return Refusal::ActionUsed;
    return weapon.slot == WeaponSlot::Bonus && !unit.bonus ? Refusal::BonusActionUsed : Refusal::Allowed;
}

void spendTime(Unit& unit, const Weapon& weapon) {
    if (usesPoints(unit)) return pay(unit, weapon.points);
    (weapon.slot == WeaponSlot::Main ? unit.main : unit.bonus) = false;
    unit.left -= weapon.setup;
}

} // namespace kombat
