#include "BattlePlayerController.h"

#include "BattleCamera.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"

namespace
{
	/** Makes a key push along the second axis (up and down) and, if wanted, backwards. */
	void MapKey(UInputMappingContext& Context, const UInputAction& Action, const FKey& Key, bool bSecondAxis = false, bool bBackwards = false)
	{
		FEnhancedActionKeyMapping& Mapping = Context.MapKey(&Action, Key);
		if (bSecondAxis) Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(&Context));
		if (bBackwards) Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(&Context));
	}
}

ABattlePlayerController::ABattlePlayerController()
{
	bShowMouseCursor = true;
	DefaultMouseCursor = EMouseCursor::Default;

	Keys = CreateDefaultSubobject<UInputMappingContext>(TEXT("Keys"));
	PanAction = CreateDefaultSubobject<UInputAction>(TEXT("Pan"));
	TurnAction = CreateDefaultSubobject<UInputAction>(TEXT("Turn"));
	DragAction = CreateDefaultSubobject<UInputAction>(TEXT("Drag"));
	ZoomAction = CreateDefaultSubobject<UInputAction>(TEXT("Zoom"));
	PanAction->ValueType = EInputActionValueType::Axis2D;
	TurnAction->ValueType = EInputActionValueType::Axis1D;
	DragAction->ValueType = EInputActionValueType::Axis1D;
	ZoomAction->ValueType = EInputActionValueType::Axis1D;
}

void ABattlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (UEnhancedInputLocalPlayerSubsystem* Input = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Input->AddMappingContext(Keys, 0);
	}
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockInFullscreen);
	SetInputMode(Mode);
}

void ABattlePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	Keys->UnmapAll();
	for (const FKey& Key : { EKeys::D, EKeys::Right }) MapKey(*Keys, *PanAction, Key);
	for (const FKey& Key : { EKeys::A, EKeys::Left }) MapKey(*Keys, *PanAction, Key, false, true);
	for (const FKey& Key : { EKeys::W, EKeys::Up }) MapKey(*Keys, *PanAction, Key, true);
	for (const FKey& Key : { EKeys::S, EKeys::Down }) MapKey(*Keys, *PanAction, Key, true, true);
	MapKey(*Keys, *TurnAction, EKeys::E);
	MapKey(*Keys, *TurnAction, EKeys::Q, false, true);
	MapKey(*Keys, *DragAction, EKeys::MouseX);
	MapKey(*Keys, *ZoomAction, EKeys::MouseWheelAxis);

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	Input->BindAction(PanAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnPan);
	Input->BindAction(TurnAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnTurn);
	Input->BindAction(DragAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnDrag);
	Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnZoom);
}

void ABattlePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	const FVector2D Push = EdgePush();
	ABattleCamera* Camera = View();
	if (Camera && !Push.IsZero()) Camera->Pan(Push, DeltaTime);
}

void ABattlePlayerController::OnPan(const FInputActionValue& Value)
{
	if (ABattleCamera* Camera = View()) Camera->Pan(Value.Get<FVector2D>(), GetWorld()->GetDeltaSeconds());
}

void ABattlePlayerController::OnTurn(const FInputActionValue& Value)
{
	if (ABattleCamera* Camera = View()) Camera->Turn(Value.Get<float>() * TurnSpeed * GetWorld()->GetDeltaSeconds());
}

void ABattlePlayerController::OnDrag(const FInputActionValue& Value)
{
	ABattleCamera* Camera = View();
	if (Camera && IsInputKeyDown(EKeys::MiddleMouseButton)) Camera->Turn(Value.Get<float>() * DragSpeed);
}

void ABattlePlayerController::OnZoom(const FInputActionValue& Value)
{
	if (ABattleCamera* Camera = View()) Camera->Zoom(Value.Get<float>());
}

FVector2D ABattlePlayerController::EdgePush() const
{
	float MouseX = 0.f, MouseY = 0.f;
	int32 Width = 0, Height = 0;
	GetViewportSize(Width, Height);
	if (EdgeWidth <= 0.f || !GetMousePosition(MouseX, MouseY)) return FVector2D::ZeroVector;
	const auto PushAlong = [this](float Mouse, int32 Size) { return Mouse < EdgeWidth ? -1.0 : Mouse > static_cast<float>(Size) - EdgeWidth ? 1.0 : 0.0; };
	return FVector2D(PushAlong(MouseX, Width), -PushAlong(MouseY, Height));
}

ABattleCamera* ABattlePlayerController::View() const
{
	return GetPawn<ABattleCamera>();
}
