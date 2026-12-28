#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Building.generated.h"

class UStaticMesh;

/**
 * A building whose storeys and roof are separate parts, so that the player can look in where his people are.
 * Each of them has a second part with its dirt, cracks and window glass, named after it with "_marks". The map builder fills it.
 */
UCLASS()
class KOMBATWAR_API ABuilding : public AActor
{
	GENERATED_BODY()

public:
	ABuilding();

	/** Adds one part for each layer of the model files, under its name there: "storey0", "storey0_marks", "roof" and so on. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void Fill(const TMap<FString, UStaticMesh*>& Meshes);

	/** Takes away the roof and every storey above this one, so that the player sees his people on it. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void LookInto(int32 Level);

	/** Shows the whole building again. */
	UFUNCTION(BlueprintCallable, Category = "Building")
	void Close();
};
