// ParkLink - game mode for the twin.

#include "ParkLinkGameMode.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "ParkLinkCameraPawn.h"
#include "ParkLinkHUD.h"
#include "ParkLinkLayoutBuilder.h"
#include "ParkLinkLog.h"
#include "ParkLinkPlayerController.h"
#include "ParkLinkSensorBase.h"

AParkLinkGameMode::AParkLinkGameMode()
{
	DefaultPawnClass = AParkLinkCameraPawn::StaticClass();
	PlayerControllerClass = AParkLinkPlayerController::StaticClass();
	HUDClass = AParkLinkHUD::StaticClass();
	LayoutBuilderClass = AParkLinkLayoutBuilder::StaticClass();
}

void AParkLinkGameMode::StartPlay()
{
	// Runs before BeginPlay is dispatched, so a builder spawned here builds in its own BeginPlay.
	UWorld* World = GetWorld();
	if (bAutoBuildLayoutIfEmpty && World && *LayoutBuilderClass)
	{
		const bool bHasDevices = static_cast<bool>(TActorIterator<AParkLinkSensorBase>(World));
		const bool bHasBuilder = static_cast<bool>(TActorIterator<AParkLinkLayoutBuilder>(World));
		if (!bHasDevices && !bHasBuilder)
		{
			UE_LOG(LogParkLink, Log, TEXT("Level has no ParkLink devices - spawning the default layout"));
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			World->SpawnActor<AParkLinkLayoutBuilder>(LayoutBuilderClass, FTransform::Identity, Params);
		}
	}
	Super::StartPlay();
}
