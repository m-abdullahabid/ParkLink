// ParkLink - game mode for the twin: orbit camera, mouse cursor, HUD.
// If the level has no ParkLink devices, it spawns a layout builder so the demo works on an empty level.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ParkLinkGameMode.generated.h"

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AParkLinkGameMode();

	virtual void StartPlay() override;

	/** Spawn a default layout when the level has no devices and no layout builder. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	bool bAutoBuildLayoutIfEmpty = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TSubclassOf<class AParkLinkLayoutBuilder> LayoutBuilderClass;
};
