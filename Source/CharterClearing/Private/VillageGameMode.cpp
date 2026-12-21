#include "VillageGameMode.h"
#include "OrbitCameraPawn.h"
#include "VillagePresentationManager.h"
#include "VillageUIWidgets.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "Blueprint/UserWidget.h"

void AVillagePlayerController::BeginPlay()
{
	Super::BeginPlay();

	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;

	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	if (IsLocalController())
	{
		RootUIWidget = CreateWidget<UCharterRootHUDWidget>(this, UCharterRootHUDWidget::StaticClass());
		if (RootUIWidget)
		{
			RootUIWidget->AddToViewport(0);
		}
	}
}

AVillageGameMode::AVillageGameMode()
{
	DefaultPawnClass = AOrbitCameraPawn::StaticClass();
	PlayerControllerClass = AVillagePlayerController::StaticClass();
}

void AVillageGameMode::BeginPlay()
{
	Super::BeginPlay();

	// Ensure presentation manager exists even if a map wasn't manually populated yet
	UWorld* World = GetWorld();
	if (World && World->IsGameWorld())
	{
		bool bFound = false;
		for (TActorIterator<AVillagePresentationManager> It(World); It; ++It)
		{
			bFound = true;
			break;
		}
		if (!bFound)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<AVillagePresentationManager>(AVillagePresentationManager::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
		}
	}
}
