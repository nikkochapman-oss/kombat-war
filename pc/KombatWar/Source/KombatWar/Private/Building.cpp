#include "Building.h"

#include "Components/StaticMeshComponent.h"

namespace
{
	const TCHAR* const Marks = TEXT("_marks");
	const TCHAR* const Storey = TEXT("storey");
	constexpr float MarksSeenTo = 8000.f; // cm: from further away, dirt and glass are too small to be worth drawing
	constexpr int32 AboveAll = MAX_int32;

	/** The storey a part belongs to, by its name. The roof lies above all of them. */
	int32 LevelOf(const FString& Layer)
	{
		return Layer.StartsWith(Storey) ? FCString::Atoi(*Layer.RightChop(FCString::Strlen(Storey))) : AboveAll;
	}
}

ABuilding::ABuilding()
{
	USceneComponent* Place = CreateDefaultSubobject<USceneComponent>(TEXT("Place"));
	Place->SetMobility(EComponentMobility::Static);
	SetRootComponent(Place);
}

void ABuilding::Fill(const TMap<FString, UStaticMesh*>& Meshes)
{
	Modify();
	for (const TPair<FString, UStaticMesh*>& Layer : Meshes)
	{
		UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this, FName(*Layer.Key), RF_Transactional);
		Part->SetMobility(EComponentMobility::Static);
		Part->SetStaticMesh(Layer.Value);
		Part->SetupAttachment(GetRootComponent());
		if (Layer.Key.EndsWith(Marks))
		{
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCullDistance(MarksSeenTo);
		}
		AddInstanceComponent(Part); // or the part is gone when the level is loaded again
		Part->RegisterComponent();
	}
}

void ABuilding::LookInto(int32 Level)
{
	for (UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(this))
	{
		const FString Layer = Part->GetName();
		const bool bShown = LevelOf(Layer) <= Level;
		Part->SetVisibility(bShown);
		// What is gone must not stop the mouse on its way to the floor below. Dirt and glass never stop it.
		Part->SetCollisionEnabled(bShown && !Layer.EndsWith(Marks) ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	}
}

void ABuilding::Close()
{
	LookInto(AboveAll);
}
