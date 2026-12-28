#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "BattleGameMode.generated.h"

/** Puts the player behind the battle camera on every battlefield, and the test battle on the field. */
UCLASS()
class KOMBATWAR_API ABattleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABattleGameMode();

	/** Puts the stage of the battle into the world before anything in it begins to play. */
	virtual void StartPlay() override;
};
