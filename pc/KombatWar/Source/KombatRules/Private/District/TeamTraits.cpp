// What a whole team earns together, and how it loses it again.
#include "Internals.h"

namespace kombat::district {
namespace {

constexpr int NIGHTS = 4, UNSEEN = 3, BROUGHT_BACK = 3, WEARY = 3; // fights in a row
constexpr int STANDS = 2;                          // attacks beaten off at one place
constexpr int DRONES = 6;                          // shot down in all
constexpr int IS_WEARY = 50, IS_RESTED = 20;       // tiredness of the team on average

void earn(Picture& picture, std::size_t team, TeamTrait trait) {
    if (has(picture, team, trait)) return;
    picture.records[team].traits.push_back(trait);
    picture.news.push_back({.kind = NewsKind::TeamEarned, .count = static_cast<int>(team), .together = trait});
}

void forget(Picture& picture, std::size_t team, TeamTrait trait) {
    if (!has(picture, team, trait)) return;
    std::erase(picture.records[team].traits, trait);
    picture.news.push_back({.kind = NewsKind::TeamLost, .count = static_cast<int>(team), .together = trait});
}

} // namespace

bool has(const Picture& picture, std::size_t team, TeamTrait trait) {
    const std::vector<TeamTrait>& traits = picture.records[team].traits;
    return std::ranges::find(traits, trait) != traits.end();
}

bool isAnyThere(const Picture& picture, PlaceId place, TeamTrait trait) {
    for (std::size_t i = 0; i < TEAMS; i++) {
        if (picture.teams[i].at == place && has(picture, i, trait)) return true;
    }
    return false;
}

int tirednessOf(const Picture& picture, std::span<const int> people) {
    int all = 0;
    for (const int id : people) all += personOf(picture, id).tiredness;
    return people.empty() ? 0 : all / static_cast<int>(people.size());
}

void earnTogether(Campaign& campaign, const Sortie& sortie, const BattleResult& result, const AfterFight& after) {
    Picture& picture = campaign.picture;
    const Operation& operation = sortie.operation;
    const Fought& entry = picture.diary.back();
    const int casualties = entry.dead + entry.wounded + entry.leftBehind;
    for (const std::size_t team : sortie.teams) {
        TeamRecord& record = picture.records[team];
        const auto count = [](int& inARow, bool goesOn) { inARow = goesOn ? inARow + 1 : 0; };
        count(record.nights, sortie.isNight);
        count(record.unseen, result.wasUnseen);
        count(record.weary, after.tiredBefore >= IS_WEARY);
        if (casualties) count(record.broughtBack, entry.leftBehind == 0);
        record.dronesDown += result.dronesLost;

        const bool isPerfectNight = sortie.isNight && result.isWon && !casualties && after.enemiesLeft == 0;
        if (record.nights >= NIGHTS || isPerfectNight) earn(picture, team, TeamTrait::OwnsTheNight);
        if (record.unseen >= UNSEEN) earn(picture, team, TeamTrait::Ghosts);
        if (operation.kind == OperationKind::Hold && result.isWon && picture.garrisons[operation.target].stood + 1 >= STANDS) earn(picture, team, TeamTrait::BridgeHolders);
        if (record.dronesDown >= DRONES) earn(picture, team, TeamTrait::DroneHunters);
        if (record.broughtBack >= BROUGHT_BACK) earn(picture, team, TeamTrait::NobodyLeftBehind);
        if (record.weary >= WEARY) earn(picture, team, TeamTrait::WornThin);
        if (entry.leftBehind) forget(picture, team, TeamTrait::NobodyLeftBehind);
    }
}

void recoverTogether(Picture& picture) {
    for (std::size_t i = 0; i < TEAMS; i++) {
        const std::vector<int> members = membersOf(picture, i);
        if (members.empty()) picture.records[i] = {}; // nobody is left who earned it
        else if (tirednessOf(picture, members) <= IS_RESTED) forget(picture, i, TeamTrait::WornThin);
    }
}

} // namespace kombat::district
