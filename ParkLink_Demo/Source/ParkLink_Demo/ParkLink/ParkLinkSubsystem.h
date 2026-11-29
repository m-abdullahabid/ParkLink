// ParkLink - live link to the bridge. One per GameInstance.
//
// Connects to the bridge WebSocket, keeps the latest state of every device, routes each
// update to the actor with the same DeviceId, and broadcasts Blueprint events.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "ParkLinkTypes.h"
#include "ParkLinkSubsystem.generated.h"

class AParkLinkSensorBase;
class IWebSocket;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkLinkDeviceUpdatedSignature, const FParkLinkDeviceState&, State);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkLinkAlarmSignature, const FParkLinkAlarm&, Alarm);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FParkLinkSnapshotSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkLinkConnectionSignature, bool, bConnected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FParkLinkSelectionSignature, AParkLinkSensorBase*, Sensor);

UCLASS()
class PARKLINK_DEMO_API UParkLinkSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Shortcut: UParkLinkSubsystem::Get(this) from any actor/widget. */
	static UParkLinkSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ------------------------------------------------------------------ events

	/** Every device change (also fired for each device in a snapshot). */
	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkDeviceUpdatedSignature OnDeviceUpdated;

	/** CO high / panic / overstay raised. */
	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkAlarmSignature OnAlarm;

	/** The alarm condition ended. */
	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkAlarmSignature OnAlarmCleared;

	/** A full snapshot was applied (on connect / reconnect). */
	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkSnapshotSignature OnSnapshotReceived;

	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkConnectionSignature OnConnectionChanged;

	/** A sensor was clicked (nullptr = selection cleared). */
	UPROPERTY(BlueprintAssignable, Category = "ParkLink")
	FParkLinkSelectionSignature OnSensorSelected;

	// -------------------------------------------------------------- connection

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void Connect();

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void Disconnect();

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsConnected() const;

	/** Ask the bridge for a fresh full snapshot. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void RequestSnapshot();

	// ------------------------------------------------------------------- state

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool GetDeviceState(const FString& DeviceId, FParkLinkDeviceState& OutState) const;

	/** All known devices, optionally filtered by type (e.g. "parking_bay") and floor (e.g. "B1"). */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	TArray<FParkLinkDeviceState> GetDevices(const FString& Type, const FString& Floor) const;

	/** Free / occupied per floor, sorted by floor name. */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	TArray<FParkLinkFloorSummary> GetFloorSummaries() const;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	TArray<FParkLinkAlarm> GetActiveAlarms() const;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsDeviceInAlarm(const FString& DeviceId) const;

	/** Find My Car: the bay a plate is parked in (case-insensitive). */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool FindBayByPlate(const FString& Plate, FParkLinkDeviceState& OutBay) const;

	// ---------------------------------------------------------------- registry

	/** Actors call this on BeginPlay. Receives the current state immediately if known. */
	void RegisterSensor(AParkLinkSensorBase* Sensor);
	void UnregisterSensor(AParkLinkSensorBase* Sensor);

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	AParkLinkSensorBase* FindSensor(const FString& DeviceId) const;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	int32 GetRegisteredSensorCount() const { return Sensors.Num(); }

	/** Every registered device actor. */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	TArray<AParkLinkSensorBase*> GetSensors() const;

	// --------------------------------------------------------------- selection

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SelectSensor(AParkLinkSensorBase* Sensor);

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	AParkLinkSensorBase* GetSelectedSensor() const { return SelectedSensor.Get(); }

private:
	void HandleConnected();
	void HandleConnectionError(const FString& Error);
	void HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
	void HandleMessage(const FString& Message);
	void ScheduleReconnect();
	void SetConnected(bool bNewConnected);

	void ApplySnapshot(const TSharedPtr<class FJsonObject>& Json);
	void ApplyDeviceState(const FParkLinkDeviceState& State);
	void ApplyAlarm(const FParkLinkAlarm& Alarm, bool bCleared);

	TSharedPtr<IWebSocket> Socket;
	FTimerHandle ReconnectTimer;
	bool bConnected = false;
	bool bWantConnection = false;
	bool bLoggedConnectError = false;

	TMap<FString, FParkLinkDeviceState> Devices;
	TMap<FString, FParkLinkAlarm> ActiveAlarms; // key: DeviceId|Reason
	TMap<FString, TWeakObjectPtr<AParkLinkSensorBase>> Sensors;
	TWeakObjectPtr<AParkLinkSensorBase> SelectedSensor;
};
