// ParkLink - input glue: mouse cursor + click on devices, floor switching, orbit <-> walk mode.
//   1..9 / PageUp / PageDown: show a floor (cutaway)     V: walk inside / back to orbit view
//   Esc / click empty space: clear selection

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "ParkLinkPlayerController.generated.h"

class AParkLinkCameraPawn;
class AParkLinkCCTV;
class AParkLinkParkingBay;
class AParkLinkRouteLine;
class AParkLinkSensorBase;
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

	// ------------------------------------------------------------- CCTV feed panel

	/** Show this camera's feed in the HUD. bAimAtTarget turns the camera towards Target (an incident). */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|CCTV")
	void OpenFeed(AParkLinkCCTV* Camera, bool bAimAtTarget, FVector Target);

	UFUNCTION(BlueprintCallable, Category = "ParkLink|CCTV")
	void CloseFeed();

	UFUNCTION(BlueprintPure, Category = "ParkLink|CCTV")
	AParkLinkCCTV* GetFeedCamera() const { return FeedCamera.Get(); }

	/** Why the feed is open, e.g. "CO alarm at B1-CO-002" (empty when opened by a click). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|CCTV")
	FString GetFeedReason() const { return FeedReason; }

	/** Nearest CCTV on the same floor as Location. */
	UFUNCTION(BlueprintPure, Category = "ParkLink|CCTV")
	AParkLinkCCTV* FindNearestCamera(const FVector& Location, const FString& FloorId) const;

	// ------------------------------------------------------------- Find My Car (Enter)

	/** Find a plate: highlight its bay, draw the route from the entrance, fly the camera there. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|FindCar")
	bool FindCar(const FString& Plate);

	UFUNCTION(BlueprintCallable, Category = "ParkLink|FindCar")
	void ClearFindCar();

	/** True while the plate input box is open (keyboard goes to the box). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|FindCar")
	bool IsTypingPlate() const { return bTypingPlate; }

	UFUNCTION(BlueprintPure, Category = "ParkLink|FindCar")
	FString GetPlateInput() const { return PlateInput; }

	/** Last Find My Car result line (empty when none). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|FindCar")
	FString GetFindCarMessage() const { return FindCarMessage; }

	UFUNCTION(BlueprintPure, Category = "ParkLink|FindCar")
	bool WasFindCarSuccessful() const { return bFindCarFound; }

	/** A plate that is parked right now (shown as a hint in the input box). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|FindCar")
	FString GetExamplePlate() const { return ExamplePlate; }

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;

	void ApplyOrbitInput();
	void ApplyWalkInput();
	void TickTour(float DeltaTime);
	void RunTourStep(int32 Step);
	void FocusSensor(class AParkLinkSensorBase* Sensor);
	void ShowFloorOverview(const FString& FloorId, bool bOrbit);
	void UpdateLabels();
	void TickPlateTyping();
	FString PickExamplePlate(const FString& PreferFloor) const;

	UFUNCTION()
	void HandleAlarm(const FParkLinkAlarm& Alarm);

	UFUNCTION()
	void HandleAlarmCleared(const FParkLinkAlarm& Alarm);

	UFUNCTION()
	void HandleSensorSelected(AParkLinkSensorBase* Sensor);

	UFUNCTION()
	void HandleDeviceUpdated(const FParkLinkDeviceState& State);

	bool bTourRunning = false;
	float TourTime = 0.f;
	int32 TourStep = 0;
	FString TourCaption;
	bool bFollowNextParkedCar = false;
	bool bBoundEvents = false;

	// CCTV
	TWeakObjectPtr<AParkLinkCCTV> FeedCamera;
	FString FeedReason;
	FString FeedAlarmDevice; // feed closes when this device's alarm clears

	// Find My Car
	bool bTypingPlate = false;
	FString PlateInput;
	FString FindCarMessage;
	bool bFindCarFound = false;
	FString ExamplePlate;
	float ExamplePlateAge = 999.f;
	TWeakObjectPtr<AParkLinkParkingBay> HighlightedBay;
	FString TourTypingTarget;
	float TourTypingTime = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<AParkLinkRouteLine> RouteLine;

	UPROPERTY(Transient)
	TObjectPtr<AParkLinkCameraPawn> OrbitPawn;

	UPROPERTY(Transient)
	TObjectPtr<AParkLinkWalker> Walker;

	bool bWalkMode = false;
	bool bSwitching = false;
};
