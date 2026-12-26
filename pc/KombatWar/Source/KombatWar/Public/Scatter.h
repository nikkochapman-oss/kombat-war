#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Scatter.generated.h"

class UStaticMesh;

/** Holds many copies of one model, such as the trees of a map, at the cost of a single object. The map builder fills it. */
UCLASS()
class KOMBATWAR_API AScatter : public AActor
{
	GENERATED_BODY()

public:
	AScatter();

	/** Replace everything in here by one copy of the model for each place, given in world space. */
	UFUNCTION(BlueprintCallable, Category = "Scatter")
	void Fill(UStaticMesh* Mesh, const TArray<FTransform>& Places, bool bBlocksUnits);

private:
	UPROPERTY(VisibleAnywhere, Category = "Scatter")
	TObjectPtr<class UHierarchicalInstancedStaticMeshComponent> Copies;
};
