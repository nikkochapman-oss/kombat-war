#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "BattleSession.h"

class AFigure;

// What is drawn over the picture of the field, flat on the screen: words over figures, lines on the land, rounds in the air.
// The stage fills these and SBattleLabels draws them. Places are in the world, in cm, and are brought to the screen in every frame.

/** Whether something is good or bad for the player. It decides the colour of words. */
enum class EBattleTone : uint8 { Plain, Good, Bad };

/** The name and the state of somebody, over his figure. It goes with the figure when that moves. */
struct FBattleTag
{
	TWeakObjectPtr<AFigure> Figure;
	FString Name;
	FString State;                         // such as "Pinned, wounded", or nothing
	FString Odds;                          // the chance to hit him with what is being aimed, or nothing
	float Hull = -1.f;                     // share of a vehicle's hull that is left, 0 to 1. Below 0 for whoever has no hull
	EBattleSide Side = EBattleSide::Players;
	bool bBody = false;                    // somebody who is down
	bool bChosen = false;                  // the one the player gives orders to: he also gets a ring at his feet
};

/** A word at a place. With a life it rises and fades; without one it stays for as long as it is in its list. */
struct FBattleNote
{
	FVector Place = FVector::ZeroVector;
	FString Text;
	EBattleTone Tone = EBattleTone::Plain;
	float Seconds = 0.f;                   // how long it lives, or 0 for one that stays
	float Age = 0.f;                       // seconds
};

/** How high above the land a word stands that belongs to a place and not to a figure, in cm. */
inline constexpr double WordAboveLand = 200.0;

/** A line on the land: a way, the edge of what can be reached, a sector of fire, a ring. BattleGround makes the points. */
struct FGroundLine
{
	TArray<FVector> Points;
	FLinearColor Colour = FLinearColor::White;
	float Width = 2.f;                     // pixels
	bool bDashed = false;
	bool bPieces = false;                  // every two points are a line of their own, as BattleGround::Edge gives them
};

/** Lines on the land, and the words that belong to them. */
struct FGroundMarks
{
	TArray<FGroundLine> Lines;
	TArray<FBattleNote> Words;
};

/** A round on its way. */
struct FTracer
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	FLinearColor Colour = FLinearColor::White;
	float Width = 2.f;                     // pixels
	float Arc = 0.f;                       // how high above the straight line it is half way, in cm: for what is thrown or lobbed
	float Seconds = 0.1f;                  // from one end to the other
	float Age = 0.f;                       // seconds
};

/** An explosion: a ring that grows to its radius and fades. */
struct FBlast
{
	FVector Place = FVector::ZeroVector;
	float Radius = 0.f;                    // cm
	float Seconds = 0.5f;
	float Age = 0.f;                       // seconds
};

/** Everything that is drawn over the field at this moment. */
struct FBattleShow
{
	TArray<FBattleTag> Tags;
	FGroundMarks Standing;                 // what lies on the ground whatever is planned: sectors, works, the goal, collection points, smoke
	FGroundMarks Plan;                     // what the order under the mouse would do, and where the chosen one can go
	TArray<FBattleNote> Notes;             // words that rise and fade
	TArray<FTracer> Tracers;
	TArray<FBlast> Blasts;
};
