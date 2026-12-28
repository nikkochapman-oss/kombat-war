#pragma once

#include <optional>

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BattleActions.h"
#include "BattleSession.h"
#include "BattleShow.h"
#include "Playback.h"
#include "BattleStage.generated.h"

class ABattleCamera;
class AFigure;

/** One line of the group list: one of the player's people, wherever he is now, or a drone of his in the air. */
struct FBattleRow
{
	FString Name;
	FString Job;
	FString Status;                        // "3 of 7 AP", "Covers a sector", "Down, bleeding"
	float Pressure = -1.f;                 // from fire that passes close, 0 to 1. Below 0 for whoever is not on the field
	bool bChosen = false;
	bool bSpent = false;                   // he can do no more in this turn, or is not on the field
};

/** Everything that the panels say at this moment. SBattlePanel shows it, and Report() gives the same as text. */
struct FBattleScreen
{
	int32 BattleNumber = 0;                // goes up by one with every battle that begins
	FString Mission;                       // its name
	FString Briefing;
	FString Round;
	FString News;
	FString Banner;                        // across the middle while the others act and when a round begins, else empty
	EBattleTone BannerTone = EBattleTone::Plain;
	FString Hint;                          // what a click would do now, or why it would do nothing
	EBattleTone HintTone = EBattleTone::Plain;
	FString Who;                           // the chosen one, one fact to a line
	FString Card;                          // whoever is under the mouse, one fact to a line, or empty
	TArray<FBattleRow> Group;
	TArray<FBattleAction> Actions;         // the buttons of the chosen one, then the calls to the allies
	int32 Aimed = INDEX_NONE;              // the number of the action whose target is being chosen. INDEX_NONE while a click sends him somewhere
	bool bCanOrder = false;                // it is the player's turn and nothing is being played. This and the next two are true to the moment in every frame
	bool bPlaying = false;
	bool bFast = false;
	bool bOver = false;                    // the battle is over, and what follows is filled
	FString EndHeading;
	FString EndReason;
	TArray<FString> Fates;                 // one line for each of the group
};

/**
 * The test battle on the field. It keeps the battle, the figures that stand for its units, and what the player is doing: who is chosen and
 * what is being aimed. It gives his orders to the rules, lets the others act when he ends his turn, has everything played back, and then
 * brings the picture in line with the battle. It decides nothing about the battle itself.
 *
 * The functions marked BlueprintCallable are what the mouse and the keys do in the end, so that the editor's Python can play as well.
 * Those that return a truth value say whether the stage took it: it takes nothing that changes the battle while something is played or the others act.
 */
UCLASS()
class KOMBATWAR_API ABattleStage : public AActor
{
	GENERATED_BODY()

public:
	ABattleStage();

	virtual void Tick(float DeltaSeconds) override;

	/** The battle of this world, or null. */
	static ABattleStage* Find(const UWorld* World);

	// What the player does

	/** Begins a mission from the start: "assault", "hold", "raid" or "contact". The same seed gives the same battle; 0 takes a new one each time. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool StartMission(const FString& Mission, int32 Seed);
	/** The same for C++. */
	bool Start(kombat::TestMission Mission, int32 Seed);

	/** Chooses one of the player's units by its id, and looks at it. A click then sends it somewhere. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool Choose(int32 UnitId);

	/** A click on a line of the group list, counted from 0: chooses him, or only looks at where he lies if he is down. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool ChooseRow(int32 Row);

	/** Chooses the next of the player's units that can still do something. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool ChooseNext();

	/** Presses the button with this number in Screen().Actions: the order goes at once, or the next click on the field chooses its target. Pressing the one that is being aimed gives it up again. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool TakeAction(int32 Number);

	/** A click on a figure: chooses one of the player's own, fires at an enemy with what is being aimed, or takes aim at him with the first weapon. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool ClickUnit(int32 UnitId);

	/** A click on the land, in cm; the height does not count. Sends the chosen one there, or is the target of what is being aimed. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool ClickPlace(FVector Place);

	/** The mouse is over a figure: shows its card, and what a click on it would do. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void HoverUnit(int32 UnitId);

	/** The mouse is over the land, in cm: shows the way there and what it costs, or what the aimed action would do there. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void HoverPlace(FVector Place);

	/** The mouse is over neither: no card and no plan. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void HoverNothing();

	/** Gives up what is being aimed, so that a click sends the chosen one somewhere again. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void Back();

	/** Ends the player's turn. The allies and the enemy act, and then it is his turn again. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	bool EndTurn();

	/** Jumps over everything that is being played, and over the rest of the others' turn. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void Skip();

	/** Plays everything three times as fast, or at the usual pace. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void SetFast(bool bFast);

	/** May the player give an order now? */
	UFUNCTION(BlueprintPure, Category = "Battle")
	bool CanOrder() const;

	/** Everything that the panels say, as text: round, news, banner, hint, the group, the chosen one, the buttons with their numbers, every unit in sight with its id and place in metres, and the end. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	FString Report() const;

	/** Brings figures, marks and panels in line with the battle as it is now. */
	UFUNCTION(BlueprintCallable, Category = "Battle")
	void Sync();

	// For the panels and the overlay

	const FBattleScreen& Screen() const { return Told; }
	const FBattleShow& Shown() const { return Drawn; }
	/** Goes up whenever the lists of Screen() may have changed: the group, the buttons, the end. The words can change in any frame. */
	int32 Version() const { return Changes; }
	/** The figures of the units in sight: what the mouse can point at. */
	TArray<AFigure*> Figures() const;

	// For the playback

	/** The figure of a unit that is seen in the picture now, or null. A figure that is hidden because its unit went out of sight does not count. */
	AFigure* FigureOf(int32 UnitId) const;
	/** The figure of a unit, shown as it is given here. It is made if the unit had none, and seen again if it was hidden, and it has its tag from then on. Only for a unit that the player may see. */
	AFigure* Reveal(const kombat::Unit& Unit);
	/** A unit is out of the fight: its figure falls, and no longer counts as a unit. Nothing if it has no figure. */
	void Fall(int32 UnitId);
	/** A word that rises from a place, in cm, and fades. */
	void Say(const FVector& Place, const FString& Text, EBattleTone Tone);
	/** A round in the air. It is taken away when it has arrived. */
	void Fly(const FTracer& Tracer);
	/** An explosion. */
	void Burst(const FBlast& Blast);
	/** Turns the camera to a place, in cm, unless that is in the picture already. */
	void LookAt(const FVector& Place);
	/** Brings two places into the picture, and goes further away for it if need be. */
	void LookAtBoth(const FVector& First, const FVector& Second);

protected:
	/** Reads the map and begins the first mission, Assault. */
	virtual void BeginPlay() override;

private:
	/** The player's camera, or null while there is none. */
	ABattleCamera* Camera() const;
	/** Turns the camera to the player's group and towards the enemy, once for each battle, as soon as there is a camera that has begun to play. */
	void GiveFirstView();
	/** Brings the camera back to the distance that the player chose, if a long shot has taken it further away. */
	void ReturnView();

	// The turn

	bool OthersAct() const;
	/** Carries out an order of the player and has it played. False, with a hint, if the rules refuse it. */
	bool Give(const kombat::Order& Order);
	/** Gives the order of an aimed action for what was clicked. False if it cannot be aimed at that, or with the reason as the hint if it would give no order. */
	bool GiveAimed(const FBattleAction& Action, const FBattleTarget& Pointed);
	/** After an order of the player: a drone that he has just launched is chosen, and instead of a drone that is gone its pilot. */
	void ChooseAfterOrder();
	/** Has an outcome played. Until that is through, the picture is behind the battle. */
	void PlayBack(const kombat::Outcome& Outcome);
	/** Once nothing is played any more: brings the picture in line with the battle, and goes on with the turn. */
	void CatchUp();
	/** Lets the others take their next step, says whose turn has begun, and tells how the battle ended. */
	void FollowTurn();
	void BeginPhase(EBattlePhase Phase);
	void TellEnd();
	/** What is true to the moment in every frame: whether the player can order, whether something plays, and how fast. */
	void TellNow();
	/** Across the middle of the screen, for so many seconds, or until the next one if `Seconds` is 0. */
	void ShowBanner(const FString& Text, EBattleTone Tone, float Seconds = 0.f);
	void SetHint(const FString& Text, EBattleTone Tone);

	// The parts of Sync()

	void SyncFigures();
	void SyncTags();
	/** Adds the name and the state of a unit that has a figure, as it is given here. None for whoever needs none. */
	void AddTag(const kombat::Unit& Unit);
	void SyncStanding();
	void SyncReach();
	void SyncPanel();
	AFigure* NewFigure();
	void DestroyFigures();

	// What the order under the mouse would do

	/** The chosen unit if it is still on the field, else null. */
	const kombat::Unit* ChosenUnit() const;
	/** The action whose target is being chosen, or null while a click sends the chosen one somewhere. */
	const FBattleAction* AimedAction() const;
	/** The way of the chosen one to a place. Nothing if nobody is chosen who can be sent anywhere. */
	TOptional<FBattleWay> WayOfChosen(kombat::Point To) const;
	/** The mouse points at a unit, at a place or at neither: makes the plan anew if that is not what it pointed at before. */
	void PointAt(const TOptional<FBattleTarget>& Pointed);
	void PlanFor(const TOptional<FBattleTarget>& Pointed);
	void PlanWay(kombat::Point To);
	void PlanAction(const FBattleAction& Action, const FBattleTarget& Pointed);
	/** Takes away the plan, the card and the hint. */
	void DropPlan();

	FBattleSession Fought;
	FPlayback Playing;
	FBattleShow Drawn;
	FBattleScreen Told;
	int32 Changes = 0;

	int32 ChosenId = 0;                       // the unit that the player gives orders to, or 0
	std::optional<kombat::Reach> ChosenReach; // where the chosen one can go in this turn
	TOptional<FGroundLine> ReachEdge;         // its outline, while a click would send him somewhere: part of every plan
	TOptional<FBattleTarget> LastPointed;     // what the plan was made for: a unit, a place, or neither

	EBattlePhase Followed = EBattlePhase::None; // whose turn the banner and the picture have got to
	bool bPictureBehind = false;              // an outcome has been handed to the playback, and Sync() has not shown its end yet
	bool bFirstViewGiven = false;
	float BannerSeconds = 0.f;                // until the banner goes by itself, or 0 for one that stays

	/** By the id of the unit. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AFigure>> Units;

	/** Whoever has fallen, by the id he had as a unit: the player's casualties, the enemy's dead, and a destroyed vehicle until Sync() puts its wreck there. */
	UPROPERTY(Transient)
	TMap<int32, TObjectPtr<AFigure>> Bodies;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFigure>> Wrecks;
};
