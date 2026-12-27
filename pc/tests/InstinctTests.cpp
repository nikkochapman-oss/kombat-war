#include "Scene.h"
#include "Testing.h"

using namespace kombat;
using enum SoldierTrait;

namespace {

/** Two of ours beside each other, and an enemy 120 m away who fires at the first of them. */
struct Contact {
    Battle battle = scene({{0, KindId::UaRifle, openField().x, openField().z}, {0, KindId::UaGunner, openField().x, openField().z + 12}, {1, KindId::RuRifle, openField().x + 120, openField().z}});
    int target = unitAt(battle, 0).id, other = unitAt(battle, 1).id, enemy = unitAt(battle, 2).id;

    explicit Contact(Traits traits = {}) {
        findUnit(battle, other)->traits = traits;
        findUnit(battle, other)->uid = 1;
        enlist(battle);
        applyOrder(battle, order::End{});
    }
    std::optional<Outcome> fire() {
        Unit* shooter = findUnit(battle, enemy);
        if (!shooter || !findUnit(battle, target)) return std::nullopt;
        shooter->points = 10;
        return applyOrder(battle, order::Fire{enemy, WeaponId::Ak, target});
    }
};

std::optional<Instinct> reactionOf(const std::optional<Outcome>& outcome, int unit) {
    if (!outcome) return std::nullopt;
    for (const Event& event : outcome->events) {
        const event::Reacted* reacted = std::get_if<event::Reacted>(&event);
        if (reacted && reacted->unit == unit) return reacted->instinct;
    }
    return std::nullopt;
}

} // namespace

TEST("most people hit the deck when they first come under fire, and only then") {
    Contact contact;
    const std::optional<Outcome> outcome = contact.fire();
    CHECK(reactionOf(outcome, contact.other) == Instinct::HitTheDeck && findUnit(contact.battle, contact.other)->posture == Posture::Prone);
    findUnit(contact.battle, contact.other)->posture = Posture::Stand;
    contact.fire();
    CHECK(findUnit(contact.battle, contact.other)->posture == Posture::Stand);
}

TEST("an enemy whom nobody had seen startles them again") {
    Contact contact;
    contact.fire();
    for (const bool isHidden : {false, true}) {
        findUnit(contact.battle, contact.other)->posture = Posture::Stand;
        Unit& enemy = *findUnit(contact.battle, contact.enemy);
        enemy.posture = Posture::Prone;
        enemy.loud = !isHidden;
        CHECK(isAmbushing(contact.battle, enemy) == isHidden);
        const std::optional<Outcome> outcome = contact.fire();
        if (outcome) CHECK(reactionOf(outcome, contact.other).has_value() == isHidden);
    }
}

TEST("each trait has its own first reaction, and it costs nothing of the next turn") {
    const auto after = [](SoldierTrait trait) {
        Contact contact(traitsOf({trait}));
        contact.fire();
        return *findUnit(contact.battle, contact.other);
    };
    CHECK(after(Runner).posture == Posture::Prone);
    for (const SoldierTrait trait : {CalmUnderFire, Jumpy, Hothead, Reckless, Freezes}) CHECK(after(trait).posture == Posture::Stand);
    CHECK(!after(CalmUnderFire).snap && !after(Jumpy).snap && after(Hothead).snap && after(Freezes).snap);
    Contact contact;
    contact.fire();
    applyOrder(contact.battle, order::End{});
    const Unit& ours = *findUnit(contact.battle, contact.other);
    CHECK(isNear(ours.points, poolOf(ours)) && whyNoPosture(ours, Posture::Stand) == Refusal::Allowed);
}

TEST("the calm one fires back at once and rattles the enemy, unless he is pinned himself") {
    for (const double pressure : {0., 90.}) {
        Contact contact(traitsOf({CalmUnderFire}));
        findUnit(contact.battle, contact.other)->pressure = pressure;
        const std::optional<Outcome> outcome = contact.fire();
        CHECK(reactionOf(outcome, contact.other) == Instinct::FireBack && serviceOf(contact.battle, 1)->answers == (pressure == 0));
        const Unit* enemy = findUnit(contact.battle, contact.enemy);
        CHECK(!enemy || (enemy->pressure > 0) == (pressure == 0));
    }
}

TEST("experience uses the cover it has, and a beginner throws himself down beside it") {
    const Map& map = *mapOf(MapId::Village);
    const WallPost post = map.shelter.wallPosts[0][5];
    const Point behindWall = {post.x - post.outX * 60, post.z - post.outZ * 60}, inTheOpen = {post.x + post.outX * 60, post.z + post.outZ * 60};
    Battle battle = newBattle(mapOf(MapId::Village), Faction::UA, 1);
    Unit& man = addUnit(battle, 0, KindId::UaRifle, post);
    man.skill = VETERAN;
    CHECK(instinctOf(battle, man, behindWall) == Instinct::GetDown && instinctOf(battle, man, inTheOpen) == Instinct::HitTheDeck);
    man.skill = CONSCRIPT;
    CHECK(instinctOf(battle, man, behindWall) == Instinct::HitTheDeck);
}

TEST("walking into an ambush ends the walk, and only the metres walked are paid for") {
    Battle battle = scene({{0, KindId::UaRifle, openField().x, openField().z}, {1, KindId::RuRifle, openField().x + 185, openField().z, -1.5708}});
    Unit &ours = unitAt(battle, 0), &enemy = unitAt(battle, 1);
    enemy.posture = Posture::Crouch;
    enemy.skill = ELITE;
    enemy.sector = sectorFor(enemy, weapon(KindId::RuRifle, WeaponId::Ak), ours, false);
    enemy.sector->shots = 1;
    const int id = ours.id;
    int survived = 0;
    for (std::uint32_t seed = 0; seed < 20; seed++) {
        Battle played = battle;
        played.rng = seed;
        const std::optional<Outcome> outcome = applyOrder(played, order::Move{id, {openField().x + 40, openField().z}});
        const Unit* after = findUnit(std::as_const(played), id);
        if (!after) continue;
        survived++;
        CHECK(reactionOf(outcome, id) == Instinct::HitTheDeck && after->x < openField().x + 20);
        CHECK(after->points > 6.5 && isNear(after->left, after->points * strideOf(*after)));
    }
    CHECK(survived > 5);
}
