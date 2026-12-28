#include "BattleCamera.h"

#include "BattleGround.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "LandscapeSubsystem.h"
#include "TimerManager.h"

namespace
{
	constexpr float ZoomPerStep = 0.86f;
	constexpr float SecondsOfPlanting = 12.f; // enough for the 1400 pieces of grass and crops within reach of the first view, even at 30 frames a second
	constexpr double EdgeOfPicture = 0.2;     // share of the screen's width and height along each edge where a place is not well in view
	constexpr float DistanceToFrame = 1.5f;   // times the way between two places: from there both are in the picture
}

ABattleCamera::ABattleCamera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetFieldOfView(42.f); // a longer lens than usual: the battlefield looks calm and a little like a model
	SetRootComponent(Camera);
	AutoPossessPlayer = EAutoReceiveInput::Disabled;
	bUseControllerRotationYaw = false;
}

void ABattleCamera::BeginPlay()
{
	Super::BeginPlay();
	Wanted.Focus = GetActorLocation();
	Wanted.Yaw = GetActorRotation().Yaw;
	Wanted.Focus.Z = BattleGround::HeightAt(GetWorld(), Wanted.Focus);
	Shown = Wanted;
	Apply(Shown);
	// Unreal puts down grass and crops one piece per frame and in no order, which leaves the fields in view bare for twenty seconds and more.
	// While the battle opens it puts down four per frame, the nearest first. Left on, that would make the picture wait for every piece.
	if (ULandscapeSubsystem* Land = GetWorld()->GetSubsystem<ULandscapeSubsystem>())
	{
		Land->PrioritizeGrassCreation(true);
		FTimerHandle Planted;
		GetWorldTimerManager().SetTimer(Planted, FTimerDelegate::CreateWeakLambda(Land, [Land] { Land->PrioritizeGrassCreation(false); }), SecondsOfPlanting, false);
	}
}

void ABattleCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Wanted.Focus.Z = BattleGround::HeightAt(GetWorld(), Wanted.Focus);
	Shown.Focus = FMath::VInterpTo(Shown.Focus, Wanted.Focus, DeltaSeconds, Quickness);
	Shown.Distance = FMath::FInterpTo(Shown.Distance, Wanted.Distance, DeltaSeconds, Quickness);
	Shown.Yaw = FMath::FInterpTo(Shown.Yaw, Wanted.Yaw, DeltaSeconds, Quickness);
	Apply(Shown);
}

void ABattleCamera::Pan(FVector2D Direction, float DeltaSeconds)
{
	const FVector2D Step = Direction.GetClampedToMaxSize(1.0) * PanSpeed * Wanted.Distance * DeltaSeconds;
	const FRotator Heading(0.0, Wanted.Yaw, 0.0);
	LookAt(Wanted.Focus + Heading.RotateVector(FVector(Step.Y, Step.X, 0.0)));
}

void ABattleCamera::Turn(float Degrees)
{
	Wanted.Yaw += Degrees; // not wrapped round at 360, so that the view never glides the long way
}

void ABattleCamera::Zoom(float Steps)
{
	SetDistance(Wanted.Distance * FMath::Pow(ZoomPerStep, Steps));
}

void ABattleCamera::LookAt(FVector Place)
{
	Wanted.Focus.X = FMath::Clamp(Place.X, Bounds.Min.X, Bounds.Max.X);
	Wanted.Focus.Y = FMath::Clamp(Place.Y, Bounds.Min.Y, Bounds.Max.Y);
}

void ABattleCamera::BringIntoView(FVector Place)
{
	if (!IsWellInView(Place)) LookAt(Place);
}

void ABattleCamera::Frame(FVector First, FVector Second)
{
	if (IsWellInView(First) && IsWellInView(Second)) return;
	LookAt((First + Second) / 2);
	Wanted.Distance = AllowedDistance(FMath::Max(Wanted.Distance, DistanceToFrame * static_cast<float>(FVector::Dist2D(First, Second))));
}

void ABattleCamera::ReturnToOwnDistance()
{
	Wanted.Distance = OwnDistance;
}

void ABattleCamera::Face(float Degrees)
{
	Wanted.Yaw = Shown.Yaw + FMath::FindDeltaAngleDegrees(Shown.Yaw, Degrees); // the same direction, counted so that the view turns the short way
}

void ABattleCamera::SetDistance(float Centimetres)
{
	OwnDistance = AllowedDistance(Centimetres);
	Wanted.Distance = OwnDistance;
}

void ABattleCamera::SetBounds(const FBox2D& Area)
{
	Bounds = Area;
}

void ABattleCamera::Apply(const FView& View)
{
	const FRotator Direction(-PitchAt(View.Distance), View.Yaw, 0.0);
	SetActorLocationAndRotation(View.Focus - Direction.Vector() * View.Distance, Direction);
}

float ABattleCamera::AllowedDistance(float Centimetres) const
{
	return static_cast<float>(FMath::Clamp(Centimetres, DistanceRange.X, DistanceRange.Y));
}

float ABattleCamera::PitchAt(float Distance) const
{
	const double Share = FMath::Loge(Distance / DistanceRange.X) / FMath::Loge(DistanceRange.Y / DistanceRange.X);
	return static_cast<float>(FMath::Lerp(PitchRange.X, PitchRange.Y, FMath::Clamp(Share, 0.0, 1.0)));
}

bool ABattleCamera::IsWellInView(const FVector& Place) const
{
	const APlayerController* Viewer = GetController<APlayerController>();
	FVector2D OnScreen;
	if (!Viewer || !Viewer->ProjectWorldLocationToScreen(Place, OnScreen)) return false;
	int32 Width = 0, Height = 0;
	Viewer->GetViewportSize(Width, Height);
	const FVector2D Edge = FVector2D(Width, Height) * EdgeOfPicture;
	return OnScreen.X > Edge.X && OnScreen.X < Width - Edge.X && OnScreen.Y > Edge.Y && OnScreen.Y < Height - Edge.Y;
}
