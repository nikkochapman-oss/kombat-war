// What the files of the campaign use of each other and a view has no business with, by the file it is in.
#pragma once

#include <iterator>
#include <tuple>

#include "Dice.h"
#include "Kombat/District/Campaign.h"
#include "Kombat/District/Climate.h"
#include "Kombat/District/Telling.h"
#include "Recruits.h"

namespace kombat::district {

inline int within(int low, int value, int high) { return std::clamp(value, low, high); }
/** Days of work in the ground after which more of it changes nothing. */
inline constexpr int WELL_DUG = 120;
/** Morale under which somebody refuses a risky operation, leadership from which people learn more, and condition that a vehicle needs. */
inline constexpr int REFUSES_BELOW = 20, LEADS_WELL = 65, WORKS_FROM = 40;
/** Share of a whole number, in percent. */
inline int percentOf(int share, int value) { return value * share / 100; }

// ── Company.cpp ──

Person& personIn(Picture& picture, int id);
void cheer(Person& person, int by);
void tire(Person& person, int by);
/** Something has happened to the place where some of them grew up. */
void cheerLocals(Picture& picture, PlaceId home, int by);
/** Everybody who is ready, in a team or not. */
std::vector<int> readyPeople(const Picture& picture);
/** How many belong to the company, wherever they are. */
std::size_t headcountOf(const Picture& picture);
/** Who leads these people. They are not nobody. */
int leaderAmong(const Picture& picture, std::span<const int> people);
/** He is out of his team from today on. */
void send(Picture& picture, Person& person, Whereabouts to, std::optional<PlaceId> lastSeen = {});
void sendToHospital(Campaign& campaign, Person& person, PlaceId from);
/** Somebody has died, or it has become known. His friends take it hard. */
void bury(Campaign& campaign, Person& person, std::optional<PlaceId> place, bool isBroughtOut);
/** Puts somebody new on the list. References to people do not survive this. */
Person& introduce(Campaign& campaign, Person person, Whereabouts whereabouts);
/** Brigade sends somebody whom the player cannot choose, green and hard to read. */
void sendReplacement(Campaign& campaign);
/** Our people come across somebody who might join. */
void meetSomebody(Campaign& campaign, PlaceId place);
/** Does he have it, whether the player knows or not? */
bool hasTrait(const Campaign& campaign, const Person& person, TraitName trait);
/** People heal, rest and tire, and come back. */
void passNight(Campaign& campaign);
/** The nearest place of ours with a way to the depot. */
PlaceId refugeFrom(const Holders& holders, PlaceId from);
/** Headquarters packs up. The less time there is, the more stays behind: this share of the stores, in percent. */
void moveHeadquarters(Campaign& campaign, PlaceId to, int left);
/** Headquarters has to move if its place is lost or cut off. */
void checkHeadquarters(Campaign& campaign);
/** Every team at a place that is lost gets out to the nearest safe one. */
void fallBack(Campaign& campaign, PlaceId from);

// ── Chemistry.cpp ──

/** What one says of the other changes by this much. */
void change(Picture& picture, int a, int b, int by);
/** Those who fought together know each other better afterwards, for better or worse. */
void drawCloser(Campaign& campaign, const Sortie& sortie, const BattleResult& result);
/** Everybody learns from a battle, and somebody young learns most. */
void teach(Campaign& campaign, const Sortie& sortie, const BattleResult& result);
/** His best friend keeps something of his. */
void takeMemento(Picture& picture, int dead);

// ── TeamTraits.cpp ──

/** Is a team with this trait at a place of ours? */
bool isAnyThere(const Picture& picture, PlaceId place, TeamTrait trait);
/** Of these people, on average. */
int tirednessOf(const Picture& picture, std::span<const int> people);
/** How things stood before a battle and after it. */
struct AfterFight {
    int tiredBefore = 0;               // our people, on average
    int enemiesLeft = 0;               // soldiers
};
/** What the teams of a battle earn or lose by it. It is in the diary already. */
void earnTogether(Campaign& campaign, const Sortie& sortie, const BattleResult& result, const AfterFight& after);
/** Rest makes up for too many fights. */
void recoverTogether(Picture& picture);

// ── Enemy.cpp ──

Force freshForce(std::uint32_t& rng, Phase phase, PlaceId place);
/** How much fight there is in it. An ordinary soldier in the open counts 10. */
int mightOf(const Force& force);
/** The place is ours now. What is left of the enemy there gets away, if there is a way. An attack that has left it goes on. */
void take(Campaign& campaign, PlaceId place);
/** The place is his now. */
void lose(Campaign& campaign, PlaceId place, Force attackers);
/** We have beaten off his attack: what is left of it goes home. */
void repel(Campaign& campaign);
/** He digs in, brings up troops, and plans. */
void plotAtNight(Campaign& campaign);
/** Whatever he can spare nearby comes together to take this place on that day. */
void planAttack(Campaign& campaign, PlaceId from, PlaceId target, int day);
void beginAttack(Campaign& campaign);
/** He gives up what he was planning, and leaves us alone for a while. */
void giveUpAttack(Campaign& campaign);
/** All he can spare comes together against one place of ours. Returns the place. */
PlaceId planLastAttack(Campaign& campaign, int day);
/** We have broken in at a place of his. For some days he keeps more people there, and they are missing in his attacks. */
void alarm(Campaign& campaign, PlaceId place);
/** The important man is gone. His people here and next to it do not fight as well without him. */
void loseHeart(Campaign& campaign, PlaceId place);
/** He pushes on from a place he has just taken, while we are still running. */
void pushOn(Campaign& campaign, PlaceId from);
/** Nobody of ours has answered his attack today. True if brigade's soldiers held the place alone. */
bool settleWithoutUs(Campaign& campaign);

// ── Rival.cpp ──

/** Once in every phase he turns up on our radio: after a few battles, or at the latest when it ends. By then he has learned from what we did in it. */
void hearRival(Campaign& campaign, bool isPhaseOver);
/** Is he ready for this? */
bool isExpected(const Picture& picture, const Sortie& sortie);

// ── Intelligence.cpp ──

/** Somebody tells the player about a place. The report is right with this chance in percent, and says how it was on that day. */
void reportOn(Campaign& campaign, PlaceId place, Source source, int right, int day);
/** Somebody has noticed something about the coming attack. The more often, the more is known. */
void warn(Campaign& campaign, Source source, int steps = 1);
void listenAtDawn(Campaign& campaign);
/** How strong this seems to somebody who sees it all. */
Strength strengthOf(const Force& force);
/** How somebody asks. It suits one prisoner and not the other. */
enum class Manner : std::uint8_t { Usual, Calm, Talker, Hothead };
Manner mannerOf(const Campaign& campaign, const Person& person);
/** What came of a talk with a prisoner. Only after Nothing is it worth trying again. Whoever has talked has told all he knows, true or not. */
enum class Answer : std::uint8_t { Nothing, Talked, KnowsNothing, ShutUp };
Answer question(Campaign& campaign, const Captive& captive, PrisonerNature nature, Manner manner);

// ── Operations.cpp ──

/** The enemy's places next to ground of ours that has a way back. */
std::vector<PlaceId> inReach(const Holders& holders);
void offerOperations(Campaign& campaign);

// ── BattlePlan.cpp ──

/** What takes part in the battle of all that he has there. The rest is busy beside us, and bad weather keeps drones on the ground. */
Force whoComes(const BattleOrder& order);

// ── Brigade.cpp ──

void impress(Picture& picture, int by);
/** We gave up a place that brigade wanted held, and could have done otherwise. For a while it does not want to hear what we need, and the enemy pushes on. */
void disobey(Campaign& campaign, PlaceId lost);
/** What a prisoner is worth in an exchange. */
int exchangeValueOf(PrisonerRank rank);
void answerRequests(Campaign& campaign);
void supplyAtNight(Campaign& campaign);
/** Drones try to reach the teams that are cut off. */
void flySuppliesIn(Campaign& campaign);
void seekTheMissing(Campaign& campaign);

// ── Reporter.cpp ──

/** Now and then a war reporter turns up and stays for a few days. */
void expectReporter(Campaign& campaign);
/** The reporter was there. The battle is in the diary already. */
void writeStory(Campaign& campaign, Closeness closeness, const BattleResult& result);

// ── Epilogue.cpp ──

/** The last operation is over, and with it the campaign. The war goes on. */
void conclude(Campaign& campaign, bool isWon);

} // namespace kombat::district
