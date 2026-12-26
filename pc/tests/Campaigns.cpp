// How hard is the campaign? The computer plays it for both sides, many times, with each commander.
//   kombat-campaigns [campaigns for each commander = 40]
//
// The computer throws units away more freely than a careful player, so its share of victories is a lower bound. What the
// numbers are good for is comparing: battles with each other, commanders with each other, and one set of rules with the next.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <map>
#include <vector>

#include "Kombat/Battle.h"
#include "Kombat/Campaign.h"
#include "Maps.h"

using namespace kombat;

namespace {

struct Tally {
    int fought = 0, won = 0;
    double reactions = 0, stopped = 0, hurt = 0, fled = 0; // shots in the enemy's turn and how many hit, people hit in vehicles, vehicles left behind
    double army = 0, skill = 0, met = 0, lost = 0, beaten = 0, rounds = 0;

    void add(const Tally& other) {
        fought += other.fought;
        won += other.won;
        army += other.army;
        skill += other.skill;
        met += other.met;
        lost += other.lost;
        beaten += other.beaten;
        rounds += other.rounds;
        reactions += other.reactions;
        stopped += other.stopped;
        hurt += other.hurt;
        fled += other.fled;
    }
};

// ── A simple customer for headquarters ──

int countOf(const Campaign& campaign, KindId kind) { return static_cast<int>(std::ranges::count(campaign.army, kind, &Member::kind)); }

void repairAll(Campaign& campaign) {
    std::vector<Member> dearestFirst = campaign.army;
    std::ranges::stable_sort(dearestFirst, [&](const Member& a, const Member& b) { return kindOf(a.kind).price > kindOf(b.kind).price; });
    for (const Member& member : dearestFirst) repair(campaign, member.id);
}

/** Buys what the army has least of, the dearest first. Two squads come before everything else. */
void recruitMore(Campaign& campaign) {
    for (;;) {
        std::vector<KindId> choices = offers(campaign);
        std::ranges::stable_sort(choices, [&](KindId a, KindId b) {
            const int ours = countOf(campaign, a), others = countOf(campaign, b);
            return ours != others ? ours < others : priceOf(campaign, a) > priceOf(campaign, b);
        });
        if (countOf(campaign, KindId::UaSquad) < 2) choices.insert(choices.begin(), KindId::UaSquad);
        if (std::ranges::none_of(choices, [&](KindId kind) { return recruit(campaign, kind); })) return;
    }
}

/** Parts for the tanks and fighting vehicles, once the army is full or nothing else can be had. */
void fitParts(Campaign& campaign) {
    std::vector<int> ids;
    for (const Member& member : campaign.army) {
        if (branchOf(member.kind) == Branch::Vehicles) ids.push_back(member.id);
    }
    for (const Upgrade part : {Upgrade::Cage, Upgrade::Bricks, Upgrade::Screens, Upgrade::Jammer, Upgrade::Netting}) {
        for (const int id : ids) fit(campaign, id, part);
    }
}

// ── Playing ──

/** What hit people inside vehicles: the weapon and the kind of vehicle. */
using Causes = std::map<std::pair<std::string_view, std::string_view>, int>;

/** Fills in what happened along the way. */
void playOut(Battle& battle, Tally& row, Causes& causes) {
    Commander commander;
    while (!battle.over) {
        std::map<int, KindId> kinds;
        for (const Unit& unit : battle.units) kinds[unit.id] = unit.kind;
        std::optional<Outcome> outcome = commander.step(battle);
        if (!outcome) outcome = applyOrder(battle, order::End{});
        const event::Shot* shot = nullptr;
        for (const Event& event : outcome->events) {
            if (const auto* fired = std::get_if<event::Shot>(&event)) {
                shot = fired;
                row.reactions += shot->reaction;
                row.stopped += shot->reaction && shot->hit;
            }
            if (const auto* hit = std::get_if<event::CrewHit>(&event); hit && shot) {
                row.hurt++;
                causes[{weaponOf(kindOf(shot->kind), shot->weapon)->name, kindOf(kinds[hit->unit]).name}]++;
            }
            row.fled += std::holds_alternative<event::Abandoned>(event);
        }
    }
}

/** Fights the next battle and counts what came of it. */
Tally fight(Campaign& campaign, Causes& causes) {
    repairAll(campaign);
    recruitMore(campaign);
    fitParts(campaign);
    Tally row;
    row.fought = 1;
    row.army = static_cast<double>(campaign.army.size());
    for (const Member& member : campaign.army) row.skill += skillFor(member.xp) / row.army;
    row.met = static_cast<double>(enemiesIn(missionOf(campaign)));
    Battle battle = *march(campaign, mapOf(missionOf(campaign).map));
    playOut(battle, row, causes);
    settle(campaign, battle);
    row.won = campaign.report->won;
    row.lost = static_cast<double>(campaign.report->lost.size());
    row.beaten = static_cast<double>(campaign.report->beaten.size());
    row.rounds = battle.turn;
    return row;
}

/** Everything that one commander went through. */
struct Career {
    std::vector<Tally> battles = std::vector<Tally>(missions().size());
    Causes causes;
    int won = 0;
};

Career play(ProfileId profile, int campaigns) {
    Career career;
    for (int seed = 1; seed <= campaigns; seed++) {
        Campaign campaign = newCampaign(static_cast<std::uint32_t>(seed), profile);
        while (!campaign.over) {
            const std::size_t stage = campaign.stage;
            career.battles[stage].add(fight(campaign, career.causes));
        }
        career.won += campaign.over == CampaignResult::Won;
    }
    return career;
}

void print(std::string_view name, const Tally& row) {
    const double n = std::max(row.fought, 1);
    std::printf("%-22.*s won %3.0f%% of %4d   %4.1f units (rank %.1f) against %4.1f   lost %4.1f, beat %4.1f   %4.1f rounds   %4.1f reactions, %4.1f hit   %4.1f hurt inside, %3.1f fled\n", static_cast<int>(name.size()), name.data(),
        100 * row.won / n, row.fought, row.army / n, row.skill / n, row.met / n, row.lost / n, row.beaten / n, row.rounds / n, row.reactions / n, row.stopped / n, row.hurt / n, row.fled / n);
}

} // namespace

int main(int count, char** arguments) {
    const int campaigns = count > 1 ? std::atoi(arguments[1]) : 40;
    for (const Mission& mission : missions()) mapOf(mission.map); // loaded before the threads start
    std::vector<std::future<Career>> careers;
    for (std::size_t i = 0; i < COUNT_OF<ProfileId>; i++) careers.push_back(std::async(std::launch::async, play, static_cast<ProfileId>(i), campaigns));

    std::vector<Tally> battles(missions().size());
    Causes causes;
    for (std::size_t i = 0; i < careers.size(); i++) {
        const Career career = careers[i].get();
        for (const auto& [what, number] : career.causes) causes[what] += number;
        Tally all;
        for (std::size_t stage = 0; stage < battles.size(); stage++) {
            all.add(career.battles[stage]);
            battles[stage].add(career.battles[stage]);
        }
        print(profileOf(static_cast<ProfileId>(i)).title, all);
        std::printf("%22s campaigns won %d of %d\n", "", career.won, campaigns);
    }
    std::printf("\n");
    for (std::size_t stage = 0; stage < battles.size(); stage++) print(missions()[stage].name, battles[stage]);
    std::printf("\nPeople hit inside vehicles, by what\n");
    for (const auto& [what, number] : causes) std::printf("%6d  %.*s, in %.*s\n", number, static_cast<int>(what.first.size()), what.first.data(), static_cast<int>(what.second.size()), what.second.data());
    return 0;
}
