#pragma once

#include <optional>
#include <vector>

#include "CoreMinimal.h"
#include "Kombat/Battle.h"

// What the player can tell the chosen one to do, as buttons, and what each would bring about before it is ordered.
// Nothing is decided here: every reason and every number is asked of the rules.

/** What a button does. */
enum class EBattleDeed : uint8
{
	Fire, Sector, FinalLine, Suppress,
	CallBack, Reload, HandOver, Treat, Carry, PutDown, CollectionPoint, Launch, Recall,
	Pose, DigIn, HoldFire, FireAtWill,
	AlliesHold, AlliesPush,
};

/** What a button still needs before it is an order: nothing, an enemy, a place on the ground, or either. */
enum class EBattleAim : uint8 { Nothing, Unit, Ground, UnitOrGround };

/** One button. */
struct FBattleAction
{
	EBattleDeed Deed{};
	EBattleAim Aim = EBattleAim::Nothing;
	FString Title;                         // "Burst", "NLAW", "Treat Olena"
	FString Cost;                          // the small line beside it: "3 AP", "2 AP, 4 left", "his whole turn"
	FString Tip;                           // what it is good for, or nothing
	FString WhyNot;                        // why it cannot be used now, in the rules' words. Empty if it can
	bool bNow = false;                     // it is so already: the posture he is in, the call that the allies follow

	kombat::WeaponId Weapon{};             // of Fire, Sector, FinalLine, Suppress, Reload and HandOver
	kombat::FireMode Mode{};               // of Fire
	kombat::Posture Posture{};             // of Pose
	int32 Other = 0;                       // the casualty's id for Treat and Carry, the soldier's for CallBack, the receiver's for HandOver
};

/** What the mouse points at, or what an action is aimed at: a unit, or a place on the ground if `Unit` is 0. */
struct FBattleTarget
{
	int32 Unit = 0;
	kombat::Point At;
};

/** What a click with an action would do. */
struct FBattlePreview
{
	FString WhyNot;                        // why it would give no order, in the rules' words. Empty if it would
	FString Words;                         // for the player: the chance to hit, what a sector does, who of his own would be in a blast
	FString Spot;                          // short words at the target itself, such as "3 in the blast"
	bool bRisky = false;                   // people of his own would be hit
	TArray<double> Rings;                  // circles round the target, metres: a blast, a cloud, the ground that is kept under fire
	double Range = 0;                      // a circle round the one who acts, metres: how far he can throw. 0 for none
	std::optional<kombat::Sector> Sector;  // the ground that he would cover
};

/** A way that somebody would walk if he were sent to a place. */
struct FBattleWay
{
	std::vector<kombat::Point> Path;       // empty if he cannot go there
	FString Words;                         // what BattleWords::Way() says of it, for the end of the way
	FString WhyNot;                        // why there is no way
	TArray<int32> Danger;                  // ids of the enemies in sight who could fire at him somewhere along it
};

namespace BattleActions
{
	/** The buttons for one of the player's units, in the order in which they are shown. Those that cannot be used now are among them, with the reason. None for whoever takes no orders now: somebody off the leash, or a pilot whose drone is in the air. */
	KOMBATWAR_API TArray<FBattleAction> ActionsOf(const kombat::Battle& Battle, const kombat::Unit& Unit);

	/** The two calls to the allies, or none if the player has no allies on the field. Nobody in particular makes them. */
	KOMBATWAR_API TArray<FBattleAction> CallsOf(const kombat::Battle& Battle);

	/** The number of the action that a click on an enemy means when nothing else was chosen: a burst of the first weapon if there is time for it, else a snap shot. INDEX_NONE if neither can be fired. */
	KOMBATWAR_API int32 FirstShot(const TArray<FBattleAction>& Actions);

	/** Is it a call to the allies? Nobody in particular makes one. */
	KOMBATWAR_API bool IsCall(const FBattleAction& Action);

	/** What an action is aimed at when the mouse points at this: an enemy himself, or the place. Nothing if the action cannot be aimed at that. */
	KOMBATWAR_API TOptional<FBattleTarget> TargetOf(const kombat::Battle& Battle, const FBattleAction& Action, const FBattleTarget& Pointed);

	/** The order that an action gives. `Unit` is who acts, or null for a call to the allies. `Target` is what TargetOf() gives, and counts only for an action that is aimed. */
	KOMBATWAR_API kombat::Order OrderFor(const FBattleAction& Action, const kombat::Unit* Unit, const FBattleTarget& Target);

	/** What an aimed action would do to this target. `Unit` and `Target` as for OrderFor(). */
	KOMBATWAR_API FBattlePreview Preview(const kombat::Battle& Battle, const kombat::Unit* Unit, const FBattleAction& Action, const FBattleTarget& Target);

	/** The chance to hit this target with a Fire action, to show over it: "63%", or a dash if it cannot be fired at. Empty for what is aimed at the ground. */
	KOMBATWAR_API FString OddsOn(const kombat::Battle& Battle, const kombat::Unit& Unit, const FBattleAction& Action, const kombat::Unit& Target);

	/** The way to a place. `Reach` is flood() for this unit with the metres it has left. */
	KOMBATWAR_API FBattleWay WayTo(const kombat::Battle& Battle, const kombat::Unit& Unit, const kombat::Reach& Reach, kombat::Point To);
}
