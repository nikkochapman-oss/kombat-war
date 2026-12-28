// Plays whole campaigns on the district map with several simple kinds of player, and shows whether they can be won, whether
// they differ, and whether anybody ever gets stuck.
//   kombat-district [campaigns for each kind of player = 400] [real]
//
// The battles are fought on paper (PaperBattle.cpp), which takes a moment. With "real" the computer fights every one that has
// rules already, as in kombat-battles, and a campaign takes seconds. The paper battle is made to come near to that.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <string>

#include "DistrictPlayers.h"
#include "PaperBattle.h"
#include "RealBattle.h"

using namespace kombat;
using namespace kombat::district;

namespace {

constexpr int TOO_LONG = 200;                      // days: nobody may need that many
constexpr int A_HANDFUL = 5;                       // battles
using Counts = std::map<std::string, int, std::less<>>;

/** People who have come through a handful of battles in the company, and what became of them. */
struct Class {
    int people = 0, veterans = 0, elite = 0, flawed = 0;
};

struct Tally {
    int campaigns = 0, stuck = 0, days = 0, longest = 0;
    int fewestOffers = 100, choices = 0;           // operations on offer in the poorest morning, and those a team could start in all mornings
    int fights = 0, victories = 0;
    int holds = 0, assaultsLast = 0, assaultsWon = 0;
    int held = 0, dead = 0, home = 0, leftBehind = 0, standing = 0, commanders = 0;
    int friends = 0, enemies = 0, mementoes = 0;   // pairs who trust each other, and who do not get on
    Class young, others;
    Counts battles, fame, opinions, lastPlaces, endings;
};

void count(Counts& counts, std::string_view what) { counts[std::string(what)]++; }

/** What a player would remember of an ending. */
std::string endingOf(const Epilogue& epilogue) {
    std::string words;
    for (const std::string_view word : {keyOf(epilogue.front), keyOf(epilogue.last.kind), keyOf(epilogue.last.target), keyOf(epilogue.opinion)}) (words += word) += ' ';
    for (const Fame fame : epilogue.knownFor) (words += keyOf(fame)) += ' ';
    return words;
}

int choicesIn(const Picture& picture) {
    int choices = 0;
    for (std::size_t i = 0; i < picture.operations.size(); i++) {
        bool isPossible = false;
        for (std::size_t team = 0; team < TEAMS; team++) isPossible |= whyNot(picture, decision::Launch{.operation = i, .team = team}) == Objection::None;
        choices += isPossible;
    }
    return choices;
}

void addPeople(Tally& tally, const Picture& picture) {
    for (const district::Person& person : picture.people) {
        tally.home += person.whereabouts == Whereabouts::WentHome;
        tally.leftBehind += person.whereabouts == Whereabouts::Captured || person.whereabouts == Whereabouts::Missing;
        if (person.fights < A_HANDFUL || person.fights > A_HANDFUL + 2) continue;
        Class& of = person.age && person.age < 25 ? tally.young : tally.others;
        of.people++;
        of.veterans += skillFor(person.xp) >= VETERAN;
        of.elite += skillFor(person.xp) == ELITE;
        of.flawed += std::ranges::any_of(person.traits, [](TraitName trait) { return flawWeight(trait) > 0; });
    }
    for (const Trust& pair : picture.trust) {
        const Tie tie = tieBetween(picture, pair.a, pair.b);
        tally.friends += tie == Tie::Trusts;
        tally.enemies += tie == Tie::DoesNotGetOn;
    }
    tally.mementoes += static_cast<int>(picture.mementoes.size());
}

void add(Tally& tally, const Campaign& campaign) {
    const Epilogue& epilogue = *campaign.epilogue;
    const Picture& picture = campaign.picture;
    const bool holds = epilogue.front == FrontEnd::Holds, isAssault = epilogue.last.kind == OperationKind::Assault;
    tally.holds += holds;
    tally.assaultsLast += isAssault;
    tally.assaultsWon += isAssault && holds;
    for (const Fought& fought : picture.diary) {
        tally.fights++;
        tally.victories += fought.isWon;
        count(tally.battles, keyOf(fought.kind));
    }
    addPeople(tally, picture);
    tally.held += static_cast<int>(epilogue.held.size());
    tally.dead += static_cast<int>(epilogue.dead.size());
    tally.standing += picture.standing;
    tally.commanders += epilogue.commanders;
    for (const Fame fame : epilogue.knownFor) count(tally.fame, keyOf(fame));
    count(tally.opinions, keyOf(epilogue.opinion));
    count(tally.lastPlaces, keyOf(epilogue.last.target));
    count(tally.endings, endingOf(epilogue));
}

void play(Campaigner player, std::uint32_t seed, const Fight& fight, Tally& tally) {
    Campaign campaign = beginAs(player, seed);
    std::uint32_t rng = seed * 7919u;
    int days = 0;
    while (!campaign.epilogue && days < TOO_LONG) {
        tally.fewestOffers = std::min(tally.fewestOffers, static_cast<int>(campaign.picture.operations.size()));
        tally.choices += choicesIn(campaign.picture);
        if (!playDay(campaign, player, rng, fight)) break;
        days++;
    }
    tally.campaigns++;
    tally.days += days;
    tally.longest = std::max(tally.longest, days);
    if (campaign.epilogue) add(tally, campaign);
    else tally.stuck++;
}

double share(int number, int of) { return 100.0 * number / std::max(of, 1); }

void print(const char* title, const Counts& counts, int of) {
    std::printf("    %s:", title);
    for (const auto& [what, number] : counts) std::printf("  %s %.2f", what.c_str(), static_cast<double>(number) / of);
    std::printf("\n");
}

void print(const char* who, const Class& of) {
    std::printf("    %s after %d to %d battles: %d, of them %.0f%% veterans or better, %.0f%% elite, %.0f%% with a flaw\n", who, A_HANDFUL, A_HANDFUL + 2, of.people, share(of.veterans, of.people), share(of.elite, of.people), share(of.flawed, of.people));
}

void print(std::string_view name, const Tally& tally) {
    const int n = tally.campaigns;
    const auto each = [&](int number) { return static_cast<double>(number) / n; };
    std::printf("%s: the front holds in %.0f%%. The end is an assault in %.0f%% (won %.0f%%), otherwise a stand (won %.0f%%)\n", std::string(name).c_str(), share(tally.holds, n), share(tally.assaultsLast, n), share(tally.assaultsWon, tally.assaultsLast), share(tally.holds - tally.assaultsWon, n - tally.assaultsLast));
    std::printf("    %.1f days (at most %d), %.1f battles, %.0f%% won, stuck %d\n", each(tally.days), tally.longest, each(tally.fights), share(tally.victories, tally.fights), tally.stuck);
    std::printf("    each morning at least %d operations on offer, %.1f that a team could start\n", tally.fewestOffers, static_cast<double>(tally.choices) / tally.days);
    std::printf("    in the end %.1f places held, %.1f dead, %.1f gone home, %.1f left behind, standing %.0f, %.1f commanders\n", each(tally.held), each(tally.dead), each(tally.home), each(tally.leftBehind), each(tally.standing), each(tally.commanders));
    std::printf("    %.1f pairs who trust each other, %.1f who do not get on, %.1f mementoes\n", each(tally.friends), each(tally.enemies), each(tally.mementoes));
    print("young ones", tally.young);
    print("the others", tally.others);
    int commonest = 0;
    for (const auto& [ending, number] : tally.endings) commonest = std::max(commonest, number);
    std::printf("    %zu different endings, the commonest in %.1f%%\n", tally.endings.size(), share(commonest, n));
    print("battles in a campaign", tally.battles, n);
    print("share known for", tally.fame, n);
    print("share by brigade's opinion", tally.opinions, n);
    print("share by last place", tally.lastPlaces, n);
}

BattleResult fightForReal(const BattleOrder& order) { return canBeFought(order.kind) ? resultOf(fightItOut(order), order) : fightOnPaper(order); }

} // namespace

int main(int number, char** arguments) {
    const int campaigns = number > 1 ? std::atoi(arguments[1]) : 400;
    const bool isReal = number > 2 && std::string_view(arguments[2]) == "real";
    int stuck = 0;
    std::set<std::string> endings;
    for (std::size_t i = 0; i < std::size(CAMPAIGNER_NAMES); i++) {
        Tally tally;
        for (int seed = 1; seed <= campaigns; seed++) play(static_cast<Campaigner>(i), static_cast<std::uint32_t>(seed), isReal ? Fight(fightForReal) : Fight(fightOnPaper), tally);
        print(CAMPAIGNER_NAMES[i], tally);
        stuck += tally.stuck;
        for (const auto& [ending, times] : tally.endings) endings.insert(ending);
    }
    std::printf("%zu different endings in %zu campaigns, %d stuck\n", endings.size(), static_cast<std::size_t>(campaigns) * std::size(CAMPAIGNER_NAMES), stuck);
    return stuck ? 1 : 0;
}
