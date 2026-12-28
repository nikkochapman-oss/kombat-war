#include "Part.h"

#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

UStaticMeshComponent* NewPart(AActor& Owner, FName Name, UStaticMesh* Mesh, EComponentMobility::Type Mobility, USceneComponent* Parent)
{
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(&Owner, Name, RF_Transactional);
	Part->SetMobility(Mobility);
	Part->SetStaticMesh(Mesh);
	Part->SetupAttachment(Parent);
	Owner.AddInstanceComponent(Part); // or the part is gone when the level is loaded again
	return Part;
}
