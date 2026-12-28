#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SLeafWidget.h"

class ABattleStage;
class APlayerController;
enum class EBattleTone : uint8;

/**
 * Draws ABattleStage::Shown() flat over the picture of the field: the lines on the land, the names over the figures, the words that rise, the
 * rounds in the air and the explosions. Every place of the world is brought to the screen anew in each frame, through the player's camera.
 * The mouse goes through it.
 */
class SBattleLabels : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SBattleLabels) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ABattleStage>, Stage)
		SLATE_ARGUMENT(TWeakObjectPtr<APlayerController>, Player)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

	/** The colour of words that are good or bad for the player. The panel writes its own in the same colours. */
	static FLinearColor ColourOf(EBattleTone Tone);

private:
	TWeakObjectPtr<ABattleStage> Stage;
	TWeakObjectPtr<APlayerController> Player;
};
