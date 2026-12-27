// The one who commands on the other side. He learns how we fight, and tells us so.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int HAS_SEEN_ENOUGH = 3;                 // battles in a phase
constexpr int IS_A_HABIT = 50;                     // percent of our battles

/** What he would call this battle, apart from the hour. */
Habit habitIn(OperationKind kind) {
    using enum OperationKind;
    switch (kind) {
        case Assault: return Habit::Assaults;
        case Hold: return Habit::Stands;
        case Raid: case Snatch: case KillOrCapture: return Habit::Raids;
        default: return Habit::None; // a look, a rescue or a way out is nothing that he could wait for
    }
}

bool isNightAttack(OperationKind kind, bool isNight) { return isNight && kind != OperationKind::Hold; }

/** What we did most since the phase began, or nothing in particular. */
Habit habitOf(const Picture& picture) {
    EnumArray<Habit, int> count{};
    int fights = 0;
    for (const Fought& fought : picture.diary) {
        if (fought.day < picture.phaseBegan) continue;
        fights++;
        count[habitIn(fought.kind)]++;
        count[Habit::NightAttacks] += isNightAttack(fought.kind, fought.isNight);
    }
    for (const Habit habit : {Habit::NightAttacks, Habit::Raids, Habit::Assaults, Habit::Stands}) {
        if (count[habit] > 1 && count[habit] * 100 >= fights * IS_A_HABIT) return habit;
    }
    return Habit::None;
}

} // namespace

void hearRival(Campaign& campaign, bool isPhaseOver) {
    Picture& picture = campaign.picture;
    const auto fights = std::ranges::count_if(picture.diary, [&](const Fought& fought) { return fought.day >= picture.phaseBegan; });
    if (picture.rival.meetings > static_cast<int>(picture.phase) || (!isPhaseOver && fights < HAS_SEEN_ENOUGH)) return;
    picture.rival = {picture.rival.meetings + 1, habitOf(picture)};
    picture.news.push_back({.kind = NewsKind::HeardRival, .count = picture.rival.meetings});
}

bool isExpected(const Picture& picture, const Sortie& sortie) {
    const Habit habit = picture.rival.expects;
    if (habit == Habit::NightAttacks) return isNightAttack(sortie.operation.kind, sortie.isNight);
    return habit != Habit::None && habitIn(sortie.operation.kind) == habit;
}

} // namespace kombat::district
