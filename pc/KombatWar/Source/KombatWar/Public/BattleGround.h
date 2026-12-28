#pragma once

#include <vector>

#include "CoreMinimal.h"
#include "Kombat/Movement.h"

class APlayerController;
class UWorld;

/**
 * Where the places of the rules are in the world. The rules count in metres, x to the east and z to the south, and turn in radians clockwise
 * from north. Unreal counts in cm, X to the east and Y to the south. Heights are those of the landscape itself: never a roof or a tree, and
 * never the rules' own heights, which lie a little beside the land that is seen.
 */
namespace BattleGround
{
	/** Height of the land at a place, in cm. The height of the place itself where there is no land. */
	KOMBATWAR_API double HeightAt(const UWorld* World, const FVector& Place);

	/** A place of the rules on the land, in cm, raised above it by `Lift` cm. */
	KOMBATWAR_API FVector OnLand(const UWorld* World, kombat::Point At, double Lift = 0.0);

	/** A place of the world in the rules, in metres. Its height is left out. */
	KOMBATWAR_API kombat::Point InRules(const FVector& Place);

	/** Yaw in degrees of something whose front is +X and that looks along `Face`, a direction of the rules. A camera that looks that way has the same yaw. */
	KOMBATWAR_API float YawOf(double Face);

	/** The direction from one place to another, as the rules count it: radians, clockwise from north. */
	KOMBATWAR_API double Bearing(kombat::Point From, kombat::Point To);

	/** The short way round from one direction of the rules to another: radians between minus pi and pi, to be added to `From`. */
	KOMBATWAR_API double TurnBetween(double From, double To);

	/** The point of the land under the mouse, in cm. Roofs and trees are looked through. Nothing if the mouse is not over the land. */
	KOMBATWAR_API TOptional<FVector> UnderMouse(const APlayerController& Player);

	// Lines on the land for FGroundLine, in cm. Each has a point every few metres, so that it follows the land when it is drawn.

	/** A way from point to point. */
	KOMBATWAR_API TArray<FVector> Along(const UWorld* World, const std::vector<kombat::Point>& Path);

	/** A circle of `Radius` metres. The first point comes again at the end. */
	KOMBATWAR_API TArray<FVector> Ring(const UWorld* World, kombat::Point Centre, double Radius);

	/** The outline of a sector of fire of somebody who stands at `From`. The first point comes again at the end. */
	KOMBATWAR_API TArray<FVector> Wedge(const UWorld* World, kombat::Point From, const kombat::Sector& Sector);

	/** The edge of everything that `Reach` can get to, as single pieces: every two points are one of them. */
	KOMBATWAR_API TArray<FVector> Edge(const UWorld* World, const kombat::Reach& Reach);
}
