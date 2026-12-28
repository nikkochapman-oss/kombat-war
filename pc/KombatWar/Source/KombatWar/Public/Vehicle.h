#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Vehicle.generated.h"

class UMaterialInterface;
class UStaticMesh;

/** One joint of a vehicle and the part that sits on it, as pc/art/vehicles/vehicles.json lists them. */
USTRUCT(BlueprintType)
struct FVehicleJoint
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FName Name;

	/** The joint this one hangs on. None for the hull, and for what lies on the ground beside a wreck. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FName Parent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TObjectPtr<UStaticMesh> Mesh;

	/** Where the joint sits in its parent. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	FTransform Place;

	/** What fills each material slot of the mesh on this vehicle. The mesh cannot say: all looks of a vehicle share their wheels and tracks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Vehicle")
	TMap<FName, TObjectPtr<UMaterialInterface>> Surfaces;
};

/**
 * A vehicle put together from its parts. Every joint is a part of its own, so that turret, gun, hatches and wheels can turn.
 * See docs/PC_VEHICLES.md.
 */
UCLASS()
class KOMBATWAR_API AVehicle : public AActor
{
	GENERATED_BODY()

public:
	AVehicle();

	/** Adds one part for each joint, under its name. A parent has to come before its children. */
	UFUNCTION(BlueprintCallable, Category = "Vehicle")
	void Fill(const TArray<FVehicleJoint>& Joints);
};
