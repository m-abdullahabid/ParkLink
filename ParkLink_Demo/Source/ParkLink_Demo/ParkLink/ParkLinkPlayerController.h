// ParkLink - input glue: mouse cursor + click on devices, floor switching, orbit <-> walk mode.
//   1..9 / PageUp / PageDown: show a floor (cutaway)     V: walk inside / back to orbit view
//   Esc / click empty space: clear selection

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ParkLinkPlayerController.generated.h"

class AParkLinkCameraPawn;
class AParkLinkWalker;
struct FParkLinkAlarm;
struct FParkLinkDeviceState;

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AParkLinkPlayerController();

	virtual void PlayerTick(float DeltaTime) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TSubclassOf<AParkLinkWalker> WalkerClass;

	/** Seconds for the camera blend when switching between orbit and walk mode. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	float ModeBlendSeconds = 0.8f;

	/** Walk mode only shows device labels closer than this (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	float WalkLabelDistance = 2500.f;

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetWalkMode(bool bWalk);

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void ToggleWalkMode() { SetWalkMode(!bWalkMode); }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsWalkMode() const { return bWalkMode; }

	/** Orbit mode: cutaway to this floor and fly the camera there. Walk mode: teleport to the floor. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void GoToFloor(const FString& FloorId);

	/** +1 = one floor up, -1 = one floor down. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void StepFloor(int32 Delta);

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetCurrentFloor() const;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	AParkLinkWalker* GetWalker() const { return Walker; }

	/** CO / panic alarms make the orbit camera switch floor, fly to the sensor and select it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	bool bAutoFocusAlarms = true;

	// ------------------------------------------------------------- demo tour (T)

	/** Scripted ~2 minute camera tour with captions, for presentations and the backup video.
	 *  Pair it with Tools/record_demo.ps1, which presses the simulator keys at the matching times. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Tour")
	void StartTour();

	UFUNCTION(BlueprintCallable, Category = "ParkLink|Tour")
	void StopTour();

	UFUNCTION(BlueprintPure, Category = "ParkLink|Tour")
	bool IsTourRunning() const { return bTourRunning; }

	/** Caption for the current tour step (empty when no tour). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Tour")
	FString GetTourCaption() const { return bTourRunning ? TourCaption : FString(); }

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

	void ApplyOrbitInput();
	void ApplyWalkInput();
	void TickTour(float DeltaTime);
	void RunTourStep(int32 Step);
	void FocusSensor(class AParkLinkSensorBase* Sensor);
	void ShowFloorOverview(const FString& FloorId, bool bOrbit);

	UFUNCTION()
	void HandleAlarm(const FParkLinkAlarm& Alarm);

	UFUNCTION()
	void HandleDeviceUpdated(const FParkLinkDeviceState& State);

	bool bTourRunning = false;
	float TourTime = 0.f;
	int32 TourStep = 0;
	FString TourCaption;
	bool bFollowNextParkedCar = false;
	bool bBoundEvents = false;

	UPROPERTY(Transient)
	TObjectPtr<AParkLinkCameraPawn> OrbitPawn;

	UPROPERTY(Transient)
	TObjectPtr<AParkLinkWalker> Walker;

	bool bWalkMode = false;
	bool bSwitching = false;
};
