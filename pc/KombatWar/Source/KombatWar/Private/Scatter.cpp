#include "Scatter.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"

AScatter::AScatter()
{
	Copies = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Copies"));
	Copies->SetMobility(EComponentMobility::Static);
	SetRootComponent(Copies);
}

void AScatter::Fill(UStaticMesh* Mesh, const TArray<FTransform>& Places, bool bBlocksUnits)
{
	Modify();
	Copies->Modify();
	Copies->ClearInstances();
	Copies->SetStaticMesh(Mesh);
	Copies->SetCollisionEnabled(bBlocksUnits ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Copies->AddInstances(Places, /*bShouldReturnIndices*/ false, /*bWorldSpace*/ true);
}
