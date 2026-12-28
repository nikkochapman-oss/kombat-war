#include "BattlePlayerController.h"

#include "BattleCamera.h"
#include "BattleGround.h"
#include "BattleStage.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Figure.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "SBattleLabels.h"
#include "SBattlePanel.h"

namespace
{
	/** Makes a key push along the second axis (up and down) and, if wanted, backwards. */
	void MapKey(UInputMappingContext& Context, const UInputAction& Action, const FKey& Key, bool bSecondAxis = false, bool bBackwards = false)
	{
		FEnhancedActionKeyMapping& Mapping = Context.MapKey(&Action, Key);
		if (bSecondAxis) Mapping.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(&Context));
		if (bBackwards) Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(&Context));
	}

	/** The part of the screen that a box in the world covers, in pixels. Nothing if a corner of it is behind the camera. */
	TOptional<FBox2D> OnScreen(const APlayerController& Player, const FBox& Box)
	{
		FVector Corners[8];
		Box.GetVertices(Corners);
		FBox2D Covered(ForceInit);
		for (const FVector& Corner : Corners)
		{
			FVector2D Pixel;
			if (!Player.ProjectWorldLocationToScreen(Corner, Pixel)) return {};
			Covered += Pixel;
		}
		return Covered;
	}

	/** The figure that the mouse means: of those that it is on, or no more than `Margin` pixels beside, the one nearest to the camera. Null if there is none. */
	const AFigure* FigureUnder(const APlayerController& Player, const TArray<AFigure*>& Figures, const FVector2D& Mouse, double Margin)
	{
		FVector Eye;
		FRotator Looking;
		Player.GetPlayerViewPoint(Eye, Looking);

		const AFigure* Nearest = nullptr;
		double Least = TNumericLimits<double>::Max();
		for (const AFigure* Figure : Figures)
		{
			const FBox Extent = Figure->Extent();
			const double Away = FVector::DistSquared(Eye, Extent.GetCenter());
			if (Away >= Least) continue;
			const TOptional<FBox2D> Covered = OnScreen(Player, Extent);
			if (!Covered || !Covered->ExpandBy(Margin).IsInside(Mouse)) continue;
			Least = Away;
			Nearest = Figure;
		}
		return Nearest;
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
	ClickAction = CreateDefaultSubobject<UInputAction>(TEXT("Click"));
	BackAction = CreateDefaultSubobject<UInputAction>(TEXT("Back"));
	NextAction = CreateDefaultSubobject<UInputAction>(TEXT("Next"));
	EndTurnAction = CreateDefaultSubobject<UInputAction>(TEXT("EndTurn"));
	FastAction = CreateDefaultSubobject<UInputAction>(TEXT("Fast"));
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

	if (GEngine && GEngine->GameViewport)
	{
		ABattleStage* Battle = Stage();
		Labels = SNew(SBattleLabels).Stage(Battle).Player(this);
		Panel = SNew(SBattlePanel).Stage(Battle);
		// The overlay lies below the panel, so that no name on the field is written across a button.
		GEngine->GameViewport->AddViewportWidgetContent(Labels.ToSharedRef(), 0);
		GEngine->GameViewport->AddViewportWidgetContent(Panel.ToSharedRef(), 1);
	}
}

void ABattlePlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (GEngine && GEngine->GameViewport)
	{
		if (Panel) GEngine->GameViewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
		if (Labels) GEngine->GameViewport->RemoveViewportWidgetContent(Labels.ToSharedRef());
	}
	Panel.Reset();
	Labels.Reset();
	Super::EndPlay(EndPlayReason);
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
	MapKey(*Keys, *ClickAction, EKeys::LeftMouseButton);
	// In the editor's game window Escape ends the game before it gets here. The right button always works.
	for (const FKey& Key : { EKeys::RightMouseButton, EKeys::Escape }) MapKey(*Keys, *BackAction, Key);
	MapKey(*Keys, *NextAction, EKeys::Tab);
	MapKey(*Keys, *EndTurnAction, EKeys::Enter);
	MapKey(*Keys, *FastAction, EKeys::SpaceBar);

	UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
	Input->BindAction(PanAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnPan);
	Input->BindAction(TurnAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnTurn);
	Input->BindAction(DragAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnDrag);
	Input->BindAction(ZoomAction, ETriggerEvent::Triggered, this, &ABattlePlayerController::OnZoom);
	Input->BindAction(ClickAction, ETriggerEvent::Started, this, &ABattlePlayerController::OnClick);
	Input->BindAction(BackAction, ETriggerEvent::Started, this, &ABattlePlayerController::OnBack);
	Input->BindAction(NextAction, ETriggerEvent::Started, this, &ABattlePlayerController::OnNext);
	Input->BindAction(EndTurnAction, ETriggerEvent::Started, this, &ABattlePlayerController::OnEndTurn);
	Input->BindAction(FastAction, ETriggerEvent::Started, this, &ABattlePlayerController::OnFast);
}

void ABattlePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	const FVector2D Push = EdgePush();
	ABattleCamera* Camera = View();
	if (Camera && !Push.IsZero()) Camera->Pan(Push, DeltaTime);
	PointAt(false);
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

void ABattlePlayerController::OnClick()
{
	PointAt(true);
}

void ABattlePlayerController::OnBack()
{
	if (ABattleStage* Battle = Stage()) Battle->Back();
}

void ABattlePlayerController::OnNext()
{
	if (ABattleStage* Battle = Stage()) Battle->ChooseNext();
}

void ABattlePlayerController::OnEndTurn()
{
	if (ABattleStage* Battle = Stage()) Battle->EndTurn();
}

void ABattlePlayerController::OnFast()
{
	if (ABattleStage* Battle = Stage()) Battle->SetFast(!Battle->Screen().bFast);
}

void ABattlePlayerController::PointAt(bool bClick)
{
	ABattleStage* Battle = Stage();
	if (!Battle) return;

	// Slate is asked where the mouse is, and not the panel whether the mouse is over it: while a button is held down the panel is not told
	// that the mouse has left it, and would believe for good that it is still there.
	const bool bOverPanel = Panel && FSlateApplication::Get().GetCursorUser()->IsWidgetUnderCursor(Panel);
	FVector2D Mouse = FVector2D::ZeroVector;
	if (bOverPanel || !GetMousePosition(Mouse.X, Mouse.Y))
	{
		Battle->HoverNothing();
	}
	else if (const AFigure* Figure = FigureUnder(*this, Battle->Figures(), Mouse, PickMargin * ScreenScale()))
	{
		if (bClick) Battle->ClickUnit(Figure->UnitId());
		else Battle->HoverUnit(Figure->UnitId());
	}
	else if (const TOptional<FVector> Land = BattleGround::UnderMouse(*this))
	{
		if (bClick) Battle->ClickPlace(*Land);
		else Battle->HoverPlace(*Land);
	}
	else
	{
		Battle->HoverNothing();
	}
}

ABattleStage* ABattlePlayerController::Stage() const
{
	return ABattleStage::Find(GetWorld());
}

float ABattlePlayerController::ScreenScale() const
{
	const ULocalPlayer* Viewer = GetLocalPlayer();
	return Viewer && Viewer->ViewportClient ? Viewer->ViewportClient->GetDPIScale() : 1.f;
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
