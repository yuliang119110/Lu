#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LudingGameMode.generated.h"

UCLASS()
class LUDINGBRIDGE1935_API ALudingGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALudingGameMode();

	virtual void BeginPlay() override;

private:
	void SpawnBattlefieldActors();
};
