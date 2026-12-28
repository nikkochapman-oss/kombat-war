#include "Vehicle.h"

#include "Components/StaticMeshComponent.h"
#include "Part.h"

AVehicle::AVehicle()
{
	USceneComponent* Place = CreateDefaultSubobject<USceneComponent>(TEXT("Place"));
	Place->SetMobility(EComponentMobility::Movable);
	SetRootComponent(Place);
}

void AVehicle::Fill(const TArray<FVehicleJoint>& Joints)
{
	Modify();
	TMap<FName, USceneComponent*> Parts;
	for (const FVehicleJoint& Joint : Joints)
	{
		USceneComponent* const* Parent = Parts.Find(Joint.Parent);
		UStaticMeshComponent* Part = NewPart(*this, Joint.Name, Joint.Mesh, EComponentMobility::Movable, Parent ? *Parent : GetRootComponent());
		for (const TPair<FName, TObjectPtr<UMaterialInterface>>& Surface : Joint.Surfaces)
		{
			Part->SetMaterialByName(Surface.Key, Surface.Value);
		}
		Part->SetRelativeTransform(Joint.Place);
		Part->RegisterComponent();
		Parts.Add(Joint.Name, Part);
	}
}
