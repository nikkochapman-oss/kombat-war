#pragma once

#include <string_view>

#include "CoreMinimal.h"
#include "BattleActions.h"
#include "BattleSession.h"
#include "BattleShow.h"

/** Words that are always the same. Say() gives them. */
enum class EBattlePhrase : uint8
{
	// on buttons of the panel
	EndTurn, Fast, Skip, Briefing, Close, LookAtTheField, HowItEnded,
	// the small line and the tip of an action
	Now, HisWholeTurn, AllHeHasLeft, DivesIntoIt, DigInTip,
	// the line that tells the player what a click would do
	NobodyChosen, NotPossibleNow, TooFarForThisTurn, NoWayThere, WayIsWatched, SuppressionDoes, AlliesSetOff, FriendsInside,
	// over the field while something is played
	SectorOfFire, SnapShot, KeepTheirHeadsDown, LostItsWay, ShotDown, Down, CrewHit, Destroyed, Wounded, PlateHolds,
	OffTheLeash, CalledBack, AmmunitionGoesUp, CrewBailsOut, CollectionPointIsUp, CollectionPointOverrun,
	// across the middle of the screen
	YourAllies, TheEnemy,
	// on the ground
	CollectionPoint, RearCollectionPoint, WayOut,
};

/**
 * Every text of the battle screen that the rules do not give, in one place. They are the words of pc/test-battle.
 * No word here tells a roll of the dice, or how bad a wound is before the battle is over. That is why somebody who is grazed is "Wounded" here,
 * where the browser says how lightly.
 */
namespace BattleWords
{
	/** Words of the rules as text of Unreal. */
	KOMBATWAR_API FString Text(std::string_view Words);
	/** "Olena" of "Olena Kovalenko". */
	KOMBATWAR_API FString FirstName(std::string_view Name);

	KOMBATWAR_API FString Say(EBattlePhrase Phrase);

	// The missions

	/** The four missions in the order in which the screen offers them. */
	inline constexpr kombat::TestMission Missions[] = { kombat::TestMission::Assault, kombat::TestMission::Hold, kombat::TestMission::Raid, kombat::TestMission::FirstContact };

	/** "Take the square". */
	KOMBATWAR_API FString MissionName(kombat::TestMission Mission);
	/** What the player is told before it begins. */
	KOMBATWAR_API FString Briefing(kombat::TestMission Mission);

	// The panel

	/** "Round 3 of 24", or "Round 3" in a battle without a last round. */
	KOMBATWAR_API FString Round(const kombat::Battle& Battle);
	/** The one line about how the mission stands, such as "4 of them out of the fight". */
	KOMBATWAR_API FString News(const kombat::Battle& Battle, kombat::TestMission Mission);
	/** "Round 4", for the banner when the player's turn begins. */
	KOMBATWAR_API FString RoundBanner(const kombat::Battle& Battle);

	/** The line of the group list about the person with this uid, wherever he is now: "3 of 7 AP", "Covers a sector", "Down, bleeding", "Out". */
	KOMBATWAR_API FString Status(const kombat::Battle& Battle, int32 Uid);
	/** The same for a drone of the player's that is in the air. */
	KOMBATWAR_API FString DroneStatus(const kombat::Unit& Drone);

	/** The chosen one, one fact to a line: name, job and rank, action points, how far he still walks and how steady he is, and what troubles him. */
	KOMBATWAR_API FString Who(const kombat::Unit& Unit);
	/** The card of any unit the player can see, one fact to a line: who it is, its posture or hull, what it would do if somebody crossed its front, its story, its weapons. */
	KOMBATWAR_API FString Card(const kombat::Battle& Battle, kombat::TestMission Mission, const kombat::Unit& Unit);

	/** What a click on the field means now. `Chosen` is null if nobody is chosen, `Aimed` is null while a click sends him somewhere. */
	KOMBATWAR_API FString Hint(const kombat::Battle& Battle, const kombat::Unit* Chosen, const FBattleAction* Aimed);

	// Over the figures

	/** The first name of one of the player's people, the kind of anybody else. */
	KOMBATWAR_API FString TagName(const kombat::Unit& Unit);
	/** "Pinned", or what he would do if somebody crossed his front, and "wounded". Empty if there is nothing to say. */
	KOMBATWAR_API FString TagState(const kombat::Battle& Battle, const kombat::Unit& Unit);
	/** Of one of the player's people who is down: "Down, bleeding", "Bleeding stopped", "At the collection point" or "Dead". */
	KOMBATWAR_API FString BodyState(const kombat::Casualty& Casualty);

	// Buttons

	/**
	 * What stands on the button of a deed. `About` is the first name of whom it is about, or the short name of the weapon that is handed over;
	 * `To` is the first name of who gets it. Nothing for Fire and Pose: their buttons carry the rules' name of the mode, the weapon or the posture.
	 */
	KOMBATWAR_API FString Title(EBattleDeed Deed, const FString& About = FString(), const FString& To = FString());
	/** "3 AP". */
	KOMBATWAR_API FString Price(int32 Points);
	/** "3 AP or more". */
	KOMBATWAR_API FString PriceOrMore(int32 Points);
	/** "3 AP, 4 left". */
	KOMBATWAR_API FString PriceAndLeft(int32 Points, int32 Left);
	/** "2 AP, 12 in it, 3 left": rounds in the weapon, and magazines besides. */
	KOMBATWAR_API FString PriceOfReload(int32 Points, int32 Loaded, int32 Magazines);

	// What an order would do

	/** "34 m, 3 AP, some cover, 2 can fire at you", with a dot in the middle of the line instead of each comma. `Cover` is the share of fire that is stopped at the end of the way, for a soldier. */
	KOMBATWAR_API FString Way(double Metres, double Points, std::optional<double> Cover, int32 Watchers);
	/** "63% to hit (3 rounds, 28% each), he has cover, strikes the side, cannot get through, 12% that its ammunition blows." `Weapon` is the weapon in the mode it is fired in, `Cover` the share of fire that the target's cover stops. */
	KOMBATWAR_API FString Chance(const kombat::Forecast& Forecast, const kombat::Weapon& Weapon, const kombat::Unit& Target, double Cover);
	/** "63%": the chance that at least one round hits. A dash if the shot may not be fired or has no chance. */
	KOMBATWAR_API FString Odds(const kombat::Forecast& Forecast, const kombat::Weapon& Weapon);
	/** "Careful: Olena and Taras would be in the blast." */
	KOMBATWAR_API FString Careful(const TArray<FString>& FirstNames);
	/** "3 in the blast". */
	KOMBATWAR_API FString InTheBlast(int32 Enemies);
	/** What a sector of fire or a final line does, and how often he would fire: "..., twice. Takes all the points he has left: ...". */
	KOMBATWAR_API FString SectorDoes(bool bFinal, int32 Shots);

	// What happened

	KOMBATWAR_API FString Said(kombat::event::Note Note);
	/** "Olena is down!" */
	KOMBATWAR_API FString IsDown(std::string_view Name);
	/** "Hull -12", with a true minus sign. */
	KOMBATWAR_API FString HullLoss(double Amount);
	/** "Olena: bleeding stopped". Empty for what needs no word. */
	KOMBATWAR_API FString Aid(kombat::event::Aid::Kind Kind, std::string_view Name);
	KOMBATWAR_API EBattleTone ToneOf(kombat::event::Aid::Kind Kind);

	/** One plain line for the log about the order that the session has just carried out or refused, with who and what and where. */
	KOMBATWAR_API FString OrderLine(const FBattleSession& Session, const kombat::Order& Order);
	/** One plain line for the log about an event of that order. Never empty. The session names whoever did not live through it. */
	KOMBATWAR_API FString EventLine(const FBattleSession& Session, const kombat::Event& Event);

	// The end

	/** "The village is yours". */
	KOMBATWAR_API FString EndHeading(kombat::TestMission Mission, bool bWon);
	/** Why it ended, in a sentence. */
	KOMBATWAR_API FString EndReason(kombat::TestMission Mission, const kombat::Verdict& Verdict);
	/** "Olena Kovalenko: came through unhurt, 2 put out of action", for the person with this uid. Only once the battle is over. */
	KOMBATWAR_API FString Fate(const kombat::Battle& Battle, kombat::TestMission Mission, int32 Uid);
}
