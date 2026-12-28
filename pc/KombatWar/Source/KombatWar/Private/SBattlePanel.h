#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

class ABattleStage;
class SVerticalBox;
class SWrapBox;

/**
 * Everything on the battle screen that is words and buttons: round and news at the top left, the group as a list to click at the left, the chosen
 * one with the buttons for what he can do along the bottom, "End turn" at the bottom right, "Fast", "Skip", the briefing and the four missions
 * at the top right, the banner across the middle, and the end of the battle with everybody's fate.
 * It shows ABattleStage::Screen() and tells the stage what was pressed. Where it has no box, the mouse reaches the field.
 */
class SBattlePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SBattlePanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<ABattleStage>, Stage)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Builds the lists again when the stage's Version() has gone up. */
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;

private:
	TWeakObjectPtr<ABattleStage> Stage;
	int32 BuiltVersion = INDEX_NONE; // the stage's Version() that the lists were built from

	TSharedPtr<SVerticalBox> GroupList;
	TSharedPtr<SWrapBox> ActionList;
	TSharedPtr<SVerticalBox> FateList;

	int32 BattleShown = 0;           // the stage's BattleNumber that the next two belong to
	bool bBriefingOpen = false;
	bool bEndPutAside = false;       // the battle is over and the player wants to look at the field
};
