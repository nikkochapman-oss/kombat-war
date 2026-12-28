#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"

class AActor;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A new part of an actor that stands in a level: a mesh under a name, hung on one of the actor's parts.
 * The caller sets what is special about it and registers it.
 */
UStaticMeshComponent* NewPart(AActor& Owner, FName Name, UStaticMesh* Mesh, EComponentMobility::Type Mobility, USceneComponent* Parent);
