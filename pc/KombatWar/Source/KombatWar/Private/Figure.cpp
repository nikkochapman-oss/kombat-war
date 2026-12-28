#include "Figure.h"

#include "BattleGround.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Sizes are in cm.
	constexpr double ShapeAcross = 100.0;         // every one of the engine's plain shapes
	constexpr double SoldierAcross = 45.0;
	constexpr double StandingHeight = 130.0;      // of the body: the head comes on top
	constexpr double CrouchingHeight = 75.0;
	constexpr double LyingHeight = 30.0;
	constexpr double LyingLength = 150.0;
	constexpr double HeadAcross = 28.0;
	constexpr double HeadAboveBody = 20.0;        // its middle
	constexpr double ShoulderBelowTop = 15.0;     // of the body, and when he lies behind its front end
	constexpr double ShoulderBesideMiddle = 18.0;
	const FVector WeaponSize(90.0, 8.0, 8.0);
	const FVector HullBySize(1.5, 0.75, 0.3);     // times the size of the kind
	const FVector TurretBySize(0.6, 0.6, 0.2);
	constexpr double BarrelBySize = 1.0;          // its length
	constexpr double BarrelThickness = 20.0;
	const FVector DroneSize(80.0, 80.0, 15.0);
	constexpr double NameAboveTop = 40.0;

	const FName ColourOfShape(TEXT("Color"));     // the parameter of the engine's material for its plain shapes
	constexpr float HeadLighterBy = 1.3f;
	constexpr float ShareOfPale = 0.6f;
	const FLinearColor PaleColour(0.8f, 0.8f, 0.8f);
	const FLinearColor DeadColour(0.35f, 0.35f, 0.35f);
	const FLinearColor WreckColour(0.05f, 0.05f, 0.05f);
	const FLinearColor GunColour(0.08f, 0.08f, 0.08f);
}

AFigure::AFigure()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFound(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFound(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFound(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFound(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Cube = CubeFound.Object;
	Cylinder = CylinderFound.Object;
	Sphere = SphereFound.Object;

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Feet")));
	Turret = CreateDefaultSubobject<USceneComponent>(TEXT("Turret"));
	Turret->SetupAttachment(RootComponent);

	const auto AddPart = [this](FName Name, USceneComponent* Under)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Under);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetMaterial(0, MaterialFound.Object);
		return Part;
	};
	Body = AddPart(TEXT("Body"), RootComponent);
	Head = AddPart(TEXT("Head"), Turret);
	Gun = AddPart(TEXT("Gun"), Turret);
}

void AFigure::Show(const kombat::Unit& Unit)
{
	Id = Unit.id;
	KindShown = Unit.kind;
	SideShown = FBattleSession::SideOf(Unit);
	if (kombat::isSoldier(Unit)) BuildSoldier(Unit.posture);
	else if (kombat::kindOf(Unit).air) BuildDrone();
	else BuildVehicle();
	Paint(ColourOf(SideShown));
	MoveTo(Unit);
	TurnTo(Unit.face);
	AimAt(Unit.aim);
	SetActorHiddenInGame(false);
}

void AFigure::ShowCasualty(const kombat::Casualty& Casualty)
{
	Id = Casualty.id;
	SideShown = EBattleSide::Players;
	BuildSoldier(kombat::Posture::Prone);
	Paint(Casualty.severity == kombat::Severity::Deadly ? DeadColour : PaleColourOf(SideShown));
	MoveTo(Casualty);
}

void AFigure::ShowWreck(const kombat::Wreck& Wreck)
{
	Id = 0;
	KindShown = Wreck.kind;
	BuildVehicle();
	Paint(WreckColour);
	MoveTo(Wreck);
	TurnTo(Wreck.face);
}

void AFigure::Fall()
{
	switch (Built)
	{
	case EBuild::Soldier:
		BuildSoldier(kombat::Posture::Prone);
		Paint(PaleColourOf(SideShown));
		break;
	case EBuild::Vehicle:
		Paint(WreckColour);
		break;
	case EBuild::Drone:
		SetActorHiddenInGame(true);
		break;
	}
}

void AFigure::MoveTo(kombat::Point At)
{
	SetActorLocation(BattleGround::OnLand(GetWorld(), At));
}

void AFigure::TurnTo(double Face)
{
	AimShown += Face - FaceShown; // a turret turns with its hull, and whoever has none aims where he faces
	FaceShown = Face;
	SetActorRotation(FRotator(0.0, BattleGround::YawOf(Face), 0.0));
}

void AFigure::AimAt(double Aim)
{
	if (Built != EBuild::Vehicle)
	{
		TurnTo(Aim);
		return;
	}
	AimShown = Aim;
	Turret->SetRelativeRotation(FRotator(0.0, FMath::RadiansToDegrees(Aim - FaceShown), 0.0));
}

void AFigure::SetHeight(double Share)
{
	if (IsAircraft()) Body->SetRelativeLocation(FVector(0.0, 0.0, DroneHeight * Share));
}

bool AFigure::IsSoldier() const
{
	return Built == EBuild::Soldier;
}

bool AFigure::IsAircraft() const
{
	return Built == EBuild::Drone;
}

kombat::Point AFigure::Place() const
{
	return BattleGround::InRules(GetActorLocation());
}

FBox AFigure::Extent() const
{
	FBox Around(ForceInit);
	for (const UStaticMeshComponent* Part : { Body.Get(), Head.Get(), Gun.Get() })
	{
		if (Part->IsVisible()) Around += Part->Bounds.GetBox();
	}
	return Around;
}

FVector AFigure::Top() const
{
	FVector Above = GetActorLocation();
	Above.Z = Extent().Max.Z + NameAboveTop;
	return Above;
}

FVector AFigure::Muzzle() const
{
	if (!Gun->IsVisible()) return Body->GetComponentLocation();
	return Gun->GetComponentTransform().TransformPosition(FVector(ShapeAcross / 2, 0.0, 0.0));
}

void AFigure::BuildSoldier(kombat::Posture Stance)
{
	Built = EBuild::Soldier;
	PostureShown = Stance;
	FVector Shoulder;
	if (Stance == kombat::Posture::Prone)
	{
		// The cylinder is tipped over, so that its length lies along his front.
		ShapePart(*Body, Cylinder, FVector(0.0, 0.0, LyingHeight / 2), FVector(LyingHeight, SoldierAcross, LyingLength), FRotator(90.0, 0.0, 0.0));
		ShapePart(*Head, Sphere, FVector((LyingLength + HeadAcross) / 2, 0.0, LyingHeight / 2), FVector(HeadAcross));
		Shoulder = FVector(LyingLength / 2 - ShoulderBelowTop, ShoulderBesideMiddle, LyingHeight / 2);
	}
	else
	{
		const double Height = Stance == kombat::Posture::Crouch ? CrouchingHeight : StandingHeight;
		ShapePart(*Body, Cylinder, FVector(0.0, 0.0, Height / 2), FVector(SoldierAcross, SoldierAcross, Height));
		ShapePart(*Head, Sphere, FVector(0.0, 0.0, Height + HeadAboveBody), FVector(HeadAcross));
		Shoulder = FVector(0.0, ShoulderBesideMiddle, Height - ShoulderBelowTop);
	}
	ShapePart(*Gun, Cube, Shoulder + FVector(WeaponSize.X / 2, 0.0, 0.0), WeaponSize);
}

void AFigure::BuildVehicle()
{
	Built = EBuild::Vehicle;
	const double Size = kombat::kindOf(KindShown).size * 100.0; // the rules count it in metres
	const FVector HullSize = HullBySize * Size, TurretSize = TurretBySize * Size;
	const double TurretMiddle = HullSize.Z + TurretSize.Z / 2; // above the land
	const double BarrelLength = BarrelBySize * Size;
	ShapePart(*Body, Cube, FVector(0.0, 0.0, HullSize.Z / 2), HullSize);
	ShapePart(*Head, Cylinder, FVector(0.0, 0.0, TurretMiddle), TurretSize);
	ShapePart(*Gun, Cube, FVector((TurretSize.X + BarrelLength) / 2, 0.0, TurretMiddle), FVector(BarrelLength, BarrelThickness, BarrelThickness));
}

void AFigure::BuildDrone()
{
	Built = EBuild::Drone;
	ShapePart(*Body, Cube, FVector::ZeroVector, DroneSize);
	Head->SetVisibility(false);
	Gun->SetVisibility(false);
	SetHeight(1.0);
}

void AFigure::ShapePart(UStaticMeshComponent& Part, UStaticMesh* Mesh, const FVector& Middle, const FVector& Size, const FRotator& Turn)
{
	Part.SetStaticMesh(Mesh);
	Part.SetRelativeTransform(FTransform(Turn, Middle, Size / ShapeAcross));
	Part.SetVisibility(true);
}

void AFigure::Paint(const FLinearColor& Colour)
{
	PaintPart(*Body, Colour);
	PaintPart(*Head, FLinearColor(Colour.R * HeadLighterBy, Colour.G * HeadLighterBy, Colour.B * HeadLighterBy));
	PaintPart(*Gun, GunColour);
}

void AFigure::PaintPart(UStaticMeshComponent& Part, const FLinearColor& Colour)
{
	// The first call gives the part a material of its own, and every later one gets that back.
	if (UMaterialInstanceDynamic* Material = Part.CreateDynamicMaterialInstance(0)) Material->SetVectorParameterValue(ColourOfShape, Colour);
}

FLinearColor AFigure::ColourOf(EBattleSide Whose)
{
	if (Whose == EBattleSide::Enemy) return FLinearColor(0.80f, 0.15f, 0.10f);
	return Whose == EBattleSide::Allies ? FLinearColor(0.15f, 0.60f, 0.50f) : FLinearColor(0.10f, 0.35f, 0.90f);
}

FLinearColor AFigure::PaleColourOf(EBattleSide Whose)
{
	return FMath::Lerp(ColourOf(Whose), PaleColour, ShareOfPale);
}
