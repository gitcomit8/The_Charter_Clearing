#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "VillageGameMode.generated.h"

class UCharterRootHUDWidget;

UCLASS()
class CHARTERCLEARING_API AVillagePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

protected:
	UPROPERTY() UCharterRootHUDWidget* RootUIWidget = nullptr;
};

UCLASS()
class CHARTERCLEARING_API AVillageGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AVillageGameMode();
	virtual void BeginPlay() override;
};
