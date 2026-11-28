// ParkLink - mouse cursor + click/hover on devices.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ParkLinkPlayerController.generated.h"

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AParkLinkPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

protected:
	virtual void BeginPlay() override;
};
