#include "Kombat/Instincts.h"

#include "Rules.h"

namespace kombat {
namespace {

constexpr double CLOSE_BY = 30;       // metres from where the shots go within which people feel that they are meant
constexpr double GOOD_COVER = .5;     // behind which somebody who knows his job only crouches
constexpr double ROUND_PRESSURE = 5;  // that each round fired back puts on the enemy
constexpr double WILD_AIM = .5;

/** What his traits make him do. */
std::optional<Instinct> ownInstinct(const Unit& unit) {
    for (const SoldierTrait trait : traitsIn(unit.traits)) {
        if (detailsOf(trait).instinct) return detailsOf(trait).instinct;
    }
    return std::nullopt;
}

/** Would a good leader let him? Firing back is right for whoever lies down or has cover, and foolish upright in the open. */
bool isSensible(Instinct instinct, const Unit& unit, bool hasCover) { return instinct == Instinct::FireBack && (hasCover || unit.posture == Posture::Prone); }

void fireBack(Battle& battle, Unit& unit, int shooter, bool isWild, Action& action) {
    Unit* target = findUnit(battle, shooter);
    const Weapon* weapon = target ? readyWeapon(battle, unit, *target) : nullptr;
    if (!weapon) return;
    note(battle, unit, &ServiceRecord::answers);
    unit.snap = false;
    if (!isWild) press(*target, ROUND_PRESSURE * weapon->shots);
    fireAtOnce(battle, unit, *weapon, *target, isWild ? WILD_AIM : 1, Occasion::AtOnce, action);
}

/** `shooter`: 0 for shells, which nobody can answer. */
void react(Battle& battle, Unit& unit, int shooter, Point from, Action& action) {
    const Instinct instinct = instinctOf(battle, unit, from);
    const auto getLow = [&](Posture posture) {
        if (unit.posture < posture) unit.posture = posture;
    };
    action.events.push_back(event::Reacted{unit.id, instinct});
    switch (instinct) {
        case Instinct::HitTheDeck: return getLow(unit.carrying ? Posture::Crouch : Posture::Prone); // nobody lies down with a friend on his shoulders
        case Instinct::GetDown: return getLow(Posture::Crouch);
        case Instinct::FireBack: return fireBack(battle, unit, shooter, false, action);
        case Instinct::FireWildly: return fireBack(battle, unit, shooter, true, action);
        case Instinct::StayUp:
        case Instinct::Freeze: return;
    }
}

} // namespace

Instinct instinctOf(const Battle& battle, const Unit& unit, Point from) {
    const bool hasCover = coverFrom(battle, unit, from) >= GOOD_COVER;
    const std::optional<Instinct> own = ownInstinct(unit);
    if (own && (!isInHand(unit) || isSensible(*own, unit, hasCover))) return *own;
    if (isOffTheLeash(unit)) return Instinct::StayUp;
    return hasCover && unit.skill >= SEASONED ? Instinct::GetDown : Instinct::HitTheDeck;
}

void takeCover(Battle& battle, Unit& unit, Point from, Action& action) {
    unit.hasBeenShotAt = true;
    react(battle, unit, 0, from, action);
}

bool isAmbushing(const Battle& battle, const Unit& unit) { return battle.rules == RuleSet::Pc && !seen(battle, 1 - unit.side, unit); }

void startle(Battle& battle, int shooter, Point at, bool isAmbush, Action& action) {
    if (battle.rules != RuleSet::Pc) return;
    const auto isShooter = [&](const Unit& unit) { return unit.id == shooter; };
    const auto onField = std::ranges::find_if(battle.units, isShooter);
    const Unit& source = onField != battle.units.end() ? *onField : *std::ranges::find_if(action.gone, isShooter);
    const Point from = source;
    std::vector<int> startled;
    for (Unit& unit : battle.units) {
        if (unit.side == source.side || !isSoldier(unit) || !isFighting(unit) || gap(unit, at) > CLOSE_BY) continue;
        if (isAmbush || !unit.hasBeenShotAt) startled.push_back(unit.id);
        unit.hasBeenShotAt = true;
    }
    for (const int id : startled) {
        if (Unit* unit = findUnit(battle, id)) react(battle, *unit, shooter, from, action);
    }
}

} // namespace kombat
