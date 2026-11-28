// ParkLink - mouse cursor + click/hover on devices.

#include "ParkLinkPlayerController.h"

#include "Engine/HitResult.h"
#include "InputCoreTypes.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"

AParkLinkPlayerController::AParkLinkPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
	DefaultClickTraceChannel = ECC_Visibility;
}

void AParkLinkPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AParkLinkPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}

	// Clicking empty space (or pressing Escape) clears the selection.
	// Clicks on devices are handled by the device itself (AParkLinkSensorBase::NotifyActorOnClicked).
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		FHitResult Hit;
		GetHitResultUnderCursor(ECC_Visibility, false, Hit);
		if (!Cast<AParkLinkSensorBase>(Hit.GetActor()))
		{
			Subsystem->SelectSensor(nullptr);
		}
	}
	if (WasInputKeyJustPressed(EKeys::Escape))
	{
		Subsystem->SelectSensor(nullptr);
	}
}
