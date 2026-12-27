#include "BattleCamera.h"

#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "LandscapeProxy.h"
#include "LandscapeSubsystem.h"
#include "TimerManager.h"

namespace
{
	constexpr float ZoomPerStep = 0.86f;
	constexpr float SecondsOfPlanting = 12.f; // enough for the 1400 pieces of grass and crops within reach of the first view, even at 30 frames a second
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
	Wanted.Focus.Z = GroundHeight(Wanted.Focus);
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
	Wanted.Focus.Z = GroundHeight(Wanted.Focus);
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
	Wanted.Distance = FMath::Clamp(Wanted.Distance * FMath::Pow(ZoomPerStep, Steps), DistanceRange.X, DistanceRange.Y);
}

void ABattleCamera::LookAt(FVector Place)
{
	Wanted.Focus.X = FMath::Clamp(Place.X, Bounds.Min.X, Bounds.Max.X);
	Wanted.Focus.Y = FMath::Clamp(Place.Y, Bounds.Min.Y, Bounds.Max.Y);
}

void ABattleCamera::Apply(const FView& View)
{
	const FRotator Direction(-PitchAt(View.Distance), View.Yaw, 0.0);
	SetActorLocationAndRotation(View.Focus - Direction.Vector() * View.Distance, Direction);
}

double ABattleCamera::GroundHeight(const FVector& Place) const
{
	// The land itself is asked, not whatever lies below: the view must not climb over roofs and trees.
	for (const ALandscapeProxy* Land : TActorRange<ALandscapeProxy>(GetWorld()))
	{
		if (const TOptional<float> Height = Land->GetHeightAtLocation(Place)) return *Height;
	}
	return Place.Z;
}

float ABattleCamera::PitchAt(float Distance) const
{
	const double Share = FMath::Loge(Distance / DistanceRange.X) / FMath::Loge(DistanceRange.Y / DistanceRange.X);
	return static_cast<float>(FMath::Lerp(PitchRange.X, PitchRange.Y, FMath::Clamp(Share, 0.0, 1.0)));
}
