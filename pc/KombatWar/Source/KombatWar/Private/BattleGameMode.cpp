#include "BattleGameMode.h"

#include "BattleCamera.h"
#include "BattlePlayerController.h"
#include "BattleStage.h"
#include "Engine/World.h"

ABattleGameMode::ABattleGameMode()
{
	DefaultPawnClass = ABattleCamera::StaticClass();
	PlayerControllerClass = ABattlePlayerController::StaticClass();
}

void ABattleGameMode::StartPlay()
{
	GetWorld()->SpawnActor<ABattleStage>();
	Super::StartPlay();
}
