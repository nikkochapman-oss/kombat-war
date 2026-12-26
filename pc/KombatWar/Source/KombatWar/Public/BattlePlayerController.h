#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BattlePlayerController.generated.h"

class ABattleCamera;
class UInputAction;
class UInputMappingContext;
struct FInputActionValue;

/** Turns keys and mouse into camera moves, and later into orders. The keys are set in the constructor, so there is no input asset to keep in step. */
UCLASS()
class KOMBATWAR_API ABattlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABattlePlayerController();

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void OnPan(const FInputActionValue& Value);
	void OnTurn(const FInputActionValue& Value);
	void OnDrag(const FInputActionValue& Value);
	void OnZoom(const FInputActionValue& Value);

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
};
