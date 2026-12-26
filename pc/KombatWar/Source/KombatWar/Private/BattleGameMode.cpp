#include "BattleGameMode.h"

#include "BattleCamera.h"
#include "BattlePlayerController.h"

ABattleGameMode::ABattleGameMode()
{
	DefaultPawnClass = ABattleCamera::StaticClass();
	PlayerControllerClass = ABattlePlayerController::StaticClass();
}
