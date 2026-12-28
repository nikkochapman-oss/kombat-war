#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BattleCamera.generated.h"

class UCameraComponent;

/**
 * The player's view: it looks at a point on the ground from a chosen distance and direction, as in Jagged Alliance 3.
 * Input moves the wanted view at once; the real one glides after it.
 */
UCLASS()
class KOMBATWAR_API ABattleCamera : public APawn
{
	GENERATED_BODY()

public:
	ABattleCamera();

	virtual void Tick(float DeltaSeconds) override;

	/** Move over the ground. X is to the right of the screen, Y to the top; 1 is the usual speed. */
	void Pan(FVector2D Direction, float DeltaSeconds);

	/** Turn around the point looked at, in degrees. */
	void Turn(float Degrees);

	/** Go nearer (above 0) or further away, in steps of the mouse wheel. */
	void Zoom(float Steps);

	/** Glide to a place, for example to the unit whose turn it is. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void LookAt(FVector Place);

	/** Glide to a place unless it is well inside the picture already. */
	void BringIntoView(FVector Place);

	/** Bring two places into the picture, for example both ends of a shot. The view goes further away for it if need be, and never nearer. */
	void Frame(FVector First, FVector Second);

	/** Go back to the distance that Zoom() or SetDistance() last asked for, after Frame() has taken the view further away. */
	void ReturnToOwnDistance();

	/** Turn to a direction outright, as a yaw in degrees: 0 looks east, -90 north. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void Face(float Degrees);

	/** Go to a distance from the point looked at, in cm. */
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void SetDistance(float Centimetres);

	/** The part of the world the camera may look at from now on, in cm: that of the battle. */
	void SetBounds(const FBox2D& Area);

protected:
	virtual void BeginPlay() override;

private:
	/** What the camera looks at, and from where. */
	struct FView
	{
		FVector Focus = FVector::ZeroVector;
		float Yaw = -90.f;       // looking north: the top of the screen is the enemy's side of the map
		float Distance = 4500.f;
	};

	void Apply(const FView& View);

	/** The nearest distance to this one that the view may have, in cm. */
	float AllowedDistance(float Centimetres) const;

	/** Steep from high up, flat close to the ground. */
	float PitchAt(float Distance) const;

	/** Is a place in the picture, and not close to its edge? Never without a player who looks through this camera. */
	bool IsWellInView(const FVector& Place) const;

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UCameraComponent> Camera;

	/** Nearest and furthest view, in cm. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FVector2D DistanceRange = FVector2D(700.0, 22000.0);

	/** Angle down to the ground at the nearest and the furthest view, in degrees. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FVector2D PitchRange = FVector2D(24.0, 62.0);

	/** Share of the distance crossed per second when panning. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float PanSpeed = 0.9f;

	/** How fast the real view follows the wanted one. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float Quickness = 9.f;

	/** The part of the world the camera may look at, in cm. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FBox2D Bounds = FBox2D(FVector2D(0.0, 0.0), FVector2D(100000.0, 140000.0));

	FView Wanted;
	FView Shown;
	float OwnDistance = Wanted.Distance; // what Zoom() or SetDistance() last asked for, in cm. Frame() takes the view further away than this, and not for good
};
