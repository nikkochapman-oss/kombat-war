#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BattlePlayerController.generated.h"

class ABattleCamera;
class ABattleStage;
class SBattleLabels;
class SBattlePanel;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/**
 * Turns keys and mouse into camera moves, and into what the stage of the battle is told: what the mouse points at, a click, back, the next person,
 * the end of the turn. It also puts the panels and the overlay on the screen. The keys are set in the constructor, so there is no input asset to keep in step.
 */
UCLASS()
class KOMBATWAR_API ABattlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABattlePlayerController();

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;

private:
	void OnPan(const FInputActionValue& Value);
	void OnTurn(const FInputActionValue& Value);
	void OnDrag(const FInputActionValue& Value);
	void OnZoom(const FInputActionValue& Value);

	/** The left mouse button: a click on whatever the mouse points at. */
	void OnClick();
	/** The right mouse button or Esc: gives up what is being aimed. */
	void OnBack();
	/** Tab: the next of the player's people. */
	void OnNext();
	/** Enter: ends the turn. */
	void OnEndTurn();
	/** Space: plays fast, or at the usual pace again. */
	void OnFast();

	/** Tells the stage what the mouse points at: a figure that it is on, else the land, else nothing. With `bClick` it is a click on that. */
	void PointAt(bool bClick);
	ABattleStage* Stage() const;
	/** How many pixels of this screen are one pixel of a screen at 100 %: 2 where Windows shows everything at 200 %. */
	float ScreenScale() const;

	/** Where the mouse pushes the view when it touches the edge of the screen, or zero. */
	FVector2D EdgePush() const;
	ABattleCamera* View() const;

	/** Degrees per second while a turn key is held. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float TurnSpeed = 110.f;

	/** Degrees per unit of mouse movement while the middle button is held. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float DragSpeed = 2.4f;

	/** Width of the screen edge that scrolls the view, in pixels. 0 switches it off. */
	UPROPERTY(EditAnywhere, Category = "Camera")
	float EdgeWidth = 6.f;

	/** How far beside a figure on the screen the mouse still means it, in pixels of a screen at 100 %. */
	UPROPERTY(EditAnywhere, Category = "Battle")
	float PickMargin = 8.f;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> Keys;

	UPROPERTY()
	TObjectPtr<UInputAction> PanAction;

	UPROPERTY()
	TObjectPtr<UInputAction> TurnAction;

	UPROPERTY()
	TObjectPtr<UInputAction> DragAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ZoomAction;

	UPROPERTY()
	TObjectPtr<UInputAction> ClickAction;

	UPROPERTY()
	TObjectPtr<UInputAction> BackAction;

	UPROPERTY()
	TObjectPtr<UInputAction> NextAction;

	UPROPERTY()
	TObjectPtr<UInputAction> EndTurnAction;

	UPROPERTY()
	TObjectPtr<UInputAction> FastAction;

	TSharedPtr<SBattlePanel> Panel;
	TSharedPtr<SBattleLabels> Labels;
};
