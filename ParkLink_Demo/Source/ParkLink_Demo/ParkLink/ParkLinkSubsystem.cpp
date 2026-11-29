// ParkLink - live link to the bridge.

#include "ParkLinkSubsystem.h"

#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "IWebSocket.h"
#include "Modules/ModuleManager.h"
#include "ParkLinkLog.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TimerManager.h"
#include "WebSocketsModule.h"

UParkLinkSubsystem* UParkLinkSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UParkLinkSubsystem>() : nullptr;
}

void UParkLinkSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FModuleManager::Get().LoadModuleChecked<FWebSocketsModule>(TEXT("WebSockets"));

	if (UParkLinkSettings::Get()->bAutoConnect)
	{
		Connect();
	}
}

void UParkLinkSubsystem::Deinitialize()
{
	Disconnect();
	Sensors.Reset();
	Super::Deinitialize();
}

// ------------------------------------------------------------------ connection

void UParkLinkSubsystem::Connect()
{
	bWantConnection = true;
	if (Socket.IsValid() && (Socket->IsConnected() || bConnected))
	{
		return;
	}
	if (Socket.IsValid())
	{
		Socket->OnConnected().Clear();
		Socket->OnConnectionError().Clear();
		Socket->OnClosed().Clear();
		Socket->OnMessage().Clear();
		Socket->Close();
		Socket.Reset();
	}

	const FString Url = UParkLinkSettings::Get()->BridgeUrl;
	if (!bLoggedConnectError)
	{
		UE_LOG(LogParkLink, Log, TEXT("Connecting to bridge %s"), *Url);
	}

	Socket = FWebSocketsModule::Get().CreateWebSocket(Url);

	// Callbacks are marshalled to the game thread; a weak pointer guards against the subsystem dying first.
	TWeakObjectPtr<UParkLinkSubsystem> WeakThis(this);
	auto OnGameThread = [WeakThis](TFunction<void(UParkLinkSubsystem&)> Fn)
	{
		auto Run = [WeakThis, Fn = MoveTemp(Fn)]()
		{
			if (UParkLinkSubsystem* Self = WeakThis.Get())
			{
				Fn(*Self);
			}
		};
		if (IsInGameThread())
		{
			Run();
		}
		else
		{
			AsyncTask(ENamedThreads::GameThread, MoveTemp(Run));
		}
	};

	Socket->OnConnected().AddLambda([OnGameThread]()
	{
		OnGameThread([](UParkLinkSubsystem& Self) { Self.HandleConnected(); });
	});
	Socket->OnConnectionError().AddLambda([OnGameThread](const FString& Error)
	{
		OnGameThread([Error](UParkLinkSubsystem& Self) { Self.HandleConnectionError(Error); });
	});
	Socket->OnClosed().AddLambda([OnGameThread](int32 StatusCode, const FString& Reason, bool bWasClean)
	{
		OnGameThread([StatusCode, Reason, bWasClean](UParkLinkSubsystem& Self) { Self.HandleClosed(StatusCode, Reason, bWasClean); });
	});
	Socket->OnMessage().AddLambda([OnGameThread](const FString& Message)
	{
		OnGameThread([Message](UParkLinkSubsystem& Self) { Self.HandleMessage(Message); });
	});

	Socket->Connect();
}

void UParkLinkSubsystem::Disconnect()
{
	bWantConnection = false;
	if (UGameInstance* GameInstance = GetGameInstance())
	{
		GameInstance->GetTimerManager().ClearTimer(ReconnectTimer);
	}
	if (Socket.IsValid())
	{
		Socket->OnConnected().Clear();
		Socket->OnConnectionError().Clear();
		Socket->OnClosed().Clear();
		Socket->OnMessage().Clear();
		Socket->Close();
		Socket.Reset();
	}
	SetConnected(false);
}

bool UParkLinkSubsystem::IsConnected() const
{
	return bConnected;
}

void UParkLinkSubsystem::RequestSnapshot()
{
	if (Socket.IsValid() && bConnected)
	{
		Socket->Send(TEXT("snapshot"));
	}
}

void UParkLinkSubsystem::HandleConnected()
{
	UE_LOG(LogParkLink, Log, TEXT("Connected to bridge"));
	bLoggedConnectError = false;
	SetConnected(true);
}

void UParkLinkSubsystem::HandleConnectionError(const FString& Error)
{
	if (!bLoggedConnectError)
	{
		UE_LOG(LogParkLink, Warning, TEXT("Bridge connection failed (%s). Is 'python -m bridge' running? Retrying every %.1fs..."),
			*Error, UParkLinkSettings::Get()->ReconnectDelaySeconds);
		bLoggedConnectError = true;
	}
	SetConnected(false);
	ScheduleReconnect();
}

void UParkLinkSubsystem::HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean)
{
	UE_LOG(LogParkLink, Warning, TEXT("Bridge connection closed (%d %s)"), StatusCode, *Reason);
	SetConnected(false);
	ScheduleReconnect();
}

void UParkLinkSubsystem::ScheduleReconnect()
{
	UGameInstance* GameInstance = GetGameInstance();
	if (!bWantConnection || !GameInstance)
	{
		return;
	}
	const float Delay = FMath::Max(0.5f, UParkLinkSettings::Get()->ReconnectDelaySeconds);
	GameInstance->GetTimerManager().SetTimer(ReconnectTimer, FTimerDelegate::CreateUObject(this, &UParkLinkSubsystem::Connect), Delay, false);
}

void UParkLinkSubsystem::SetConnected(bool bNewConnected)
{
	if (bConnected != bNewConnected)
	{
		bConnected = bNewConnected;
		OnConnectionChanged.Broadcast(bConnected);
	}
}

// ---------------------------------------------------------------------- messages

void UParkLinkSubsystem::HandleMessage(const FString& Message)
{
	TSharedPtr<FJsonObject> Json;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Message);
	if (!FJsonSerializer::Deserialize(Reader, Json) || !Json.IsValid())
	{
		UE_LOG(LogParkLink, Warning, TEXT("Bad JSON from bridge: %s"), *Message.Left(200));
		return;
	}

	FString Event;
	Json->TryGetStringField(TEXT("event"), Event);

	if (Event == TEXT("snapshot"))
	{
		ApplySnapshot(Json);
	}
	else if (Event == TEXT("alarm") || Event == TEXT("alarm_cleared"))
	{
		FParkLinkAlarm Alarm;
		if (Alarm.FromJson(Json))
		{
			ApplyAlarm(Alarm, Event == TEXT("alarm_cleared"));
		}
	}
	else // "update" (or a message without "event")
	{
		FParkLinkDeviceState State;
		if (State.FromJson(Json))
		{
			ApplyDeviceState(State);
		}
	}
}

void UParkLinkSubsystem::ApplySnapshot(const TSharedPtr<FJsonObject>& Json)
{
	// Alarms first so actors know their alarm state when their device state arrives.
	TMap<FString, FParkLinkAlarm> OldAlarms = MoveTemp(ActiveAlarms);
	ActiveAlarms.Reset();

	const TArray<TSharedPtr<FJsonValue>>* AlarmArray = nullptr;
	if (Json->TryGetArrayField(TEXT("alarms"), AlarmArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *AlarmArray)
		{
			FParkLinkAlarm Alarm;
			if (Value.IsValid() && Value->Type == EJson::Object && Alarm.FromJson(Value->AsObject()))
			{
				OldAlarms.Remove(Alarm.GetKey());
				ApplyAlarm(Alarm, false);
			}
		}
	}
	// Alarms that ended while we were disconnected.
	for (const TPair<FString, FParkLinkAlarm>& Pair : OldAlarms)
	{
		ActiveAlarms.Add(Pair.Key, Pair.Value);
		ApplyAlarm(Pair.Value, true);
	}

	int32 Count = 0;
	const TArray<TSharedPtr<FJsonValue>>* DeviceArray = nullptr;
	if (Json->TryGetArrayField(TEXT("devices"), DeviceArray))
	{
		for (const TSharedPtr<FJsonValue>& Value : *DeviceArray)
		{
			FParkLinkDeviceState State;
			if (Value.IsValid() && Value->Type == EJson::Object && State.FromJson(Value->AsObject()))
			{
				ApplyDeviceState(State);
				++Count;
			}
		}
	}

	int32 Missing = 0;
	for (const TPair<FString, FParkLinkDeviceState>& Pair : Devices)
	{
		Missing += Sensors.Contains(Pair.Key) ? 0 : 1;
	}
	UE_LOG(LogParkLink, Log, TEXT("Snapshot: %d devices, %d active alarms, %d actors registered, %d devices without an actor"),
		Count, ActiveAlarms.Num(), Sensors.Num(), Missing);
	OnSnapshotReceived.Broadcast();
}

void UParkLinkSubsystem::ApplyDeviceState(const FParkLinkDeviceState& State)
{
	Devices.Add(State.DeviceId, State);

	if (UParkLinkSettings::Get()->bVerboseLogging)
	{
		UE_LOG(LogParkLink, Verbose, TEXT("Update %s -> %s"), *State.DeviceId, *State.Status);
	}

	if (AParkLinkSensorBase* Sensor = FindSensor(State.DeviceId))
	{
		Sensor->ApplyDeviceState(State);
	}
	OnDeviceUpdated.Broadcast(State);
}

void UParkLinkSubsystem::ApplyAlarm(const FParkLinkAlarm& Alarm, bool bCleared)
{
	const FString Key = Alarm.GetKey();
	if (bCleared)
	{
		if (ActiveAlarms.Remove(Key) == 0)
		{
			return; // never knew about it
		}
		UE_LOG(LogParkLink, Log, TEXT("Alarm cleared: %s %s"), *Alarm.Reason, *Alarm.DeviceId);
	}
	else
	{
		if (ActiveAlarms.Contains(Key))
		{
			ActiveAlarms.Add(Key, Alarm);
			return; // already active, refresh only
		}
		ActiveAlarms.Add(Key, Alarm);
		UE_LOG(LogParkLink, Warning, TEXT("ALARM %s: %s"), *Alarm.Reason, *Alarm.Message);
	}

	if (AParkLinkSensorBase* Sensor = FindSensor(Alarm.DeviceId))
	{
		Sensor->ApplyAlarm(Alarm, bCleared);
	}
	(bCleared ? OnAlarmCleared : OnAlarm).Broadcast(Alarm);
}

// ------------------------------------------------------------------------- state

bool UParkLinkSubsystem::GetDeviceState(const FString& DeviceId, FParkLinkDeviceState& OutState) const
{
	if (const FParkLinkDeviceState* Found = Devices.Find(DeviceId))
	{
		OutState = *Found;
		return true;
	}
	return false;
}

TArray<FParkLinkDeviceState> UParkLinkSubsystem::GetDevices(const FString& Type, const FString& Floor) const
{
	TArray<FParkLinkDeviceState> Out;
	for (const TPair<FString, FParkLinkDeviceState>& Pair : Devices)
	{
		if ((Type.IsEmpty() || Pair.Value.Type == Type) && (Floor.IsEmpty() || Pair.Value.Floor == Floor))
		{
			Out.Add(Pair.Value);
		}
	}
	Out.Sort([](const FParkLinkDeviceState& A, const FParkLinkDeviceState& B) { return A.DeviceId < B.DeviceId; });
	return Out;
}

TArray<FParkLinkFloorSummary> UParkLinkSubsystem::GetFloorSummaries() const
{
	TMap<FString, FParkLinkFloorSummary> ByFloor;
	for (const TPair<FString, FParkLinkDeviceState>& Pair : Devices)
	{
		const FParkLinkDeviceState& State = Pair.Value;
		if (State.Type != ParkLinkDeviceTypes::ParkingBay)
		{
			continue;
		}
		FParkLinkFloorSummary& Summary = ByFloor.FindOrAdd(State.Floor);
		Summary.Floor = State.Floor;
		++Summary.Total;
		++(State.IsOccupied() ? Summary.Occupied : Summary.Free);
	}
	TArray<FParkLinkFloorSummary> Out;
	ByFloor.GenerateValueArray(Out);
	Out.Sort([](const FParkLinkFloorSummary& A, const FParkLinkFloorSummary& B) { return A.Floor < B.Floor; });
	return Out;
}

TArray<FParkLinkAlarm> UParkLinkSubsystem::GetActiveAlarms() const
{
	TArray<FParkLinkAlarm> Out;
	ActiveAlarms.GenerateValueArray(Out);
	Out.Sort([](const FParkLinkAlarm& A, const FParkLinkAlarm& B) { return A.Timestamp > B.Timestamp; }); // newest first
	return Out;
}

bool UParkLinkSubsystem::IsDeviceInAlarm(const FString& DeviceId) const
{
	for (const TPair<FString, FParkLinkAlarm>& Pair : ActiveAlarms)
	{
		if (Pair.Value.DeviceId == DeviceId)
		{
			return true;
		}
	}
	return false;
}

bool UParkLinkSubsystem::FindBayByPlate(const FString& Plate, FParkLinkDeviceState& OutBay) const
{
	const FString Wanted = Plate.TrimStartAndEnd();
	for (const TPair<FString, FParkLinkDeviceState>& Pair : Devices)
	{
		if (Pair.Value.Type == ParkLinkDeviceTypes::ParkingBay && Pair.Value.IsOccupied() && Pair.Value.Plate.Equals(Wanted, ESearchCase::IgnoreCase))
		{
			OutBay = Pair.Value;
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------- registry

void UParkLinkSubsystem::RegisterSensor(AParkLinkSensorBase* Sensor)
{
	if (!Sensor || Sensor->DeviceId.IsEmpty())
	{
		return;
	}
	if (const TWeakObjectPtr<AParkLinkSensorBase>* Existing = Sensors.Find(Sensor->DeviceId))
	{
		if (Existing->IsValid() && Existing->Get() != Sensor)
		{
			UE_LOG(LogParkLink, Warning, TEXT("Duplicate DeviceId '%s' on %s and %s - only the last one receives data"),
				*Sensor->DeviceId, *Existing->Get()->GetName(), *Sensor->GetName());
		}
	}
	Sensors.Add(Sensor->DeviceId, Sensor);

	// Late joiner: give it the current state and alarms right away.
	for (const TPair<FString, FParkLinkAlarm>& Pair : ActiveAlarms)
	{
		if (Pair.Value.DeviceId == Sensor->DeviceId)
		{
			Sensor->ApplyAlarm(Pair.Value, false);
		}
	}
	if (const FParkLinkDeviceState* State = Devices.Find(Sensor->DeviceId))
	{
		Sensor->ApplyDeviceState(*State);
	}
}

void UParkLinkSubsystem::UnregisterSensor(AParkLinkSensorBase* Sensor)
{
	if (!Sensor)
	{
		return;
	}
	if (const TWeakObjectPtr<AParkLinkSensorBase>* Existing = Sensors.Find(Sensor->DeviceId))
	{
		if (!Existing->IsValid() || Existing->Get() == Sensor)
		{
			Sensors.Remove(Sensor->DeviceId);
		}
	}
	if (SelectedSensor.Get() == Sensor)
	{
		SelectSensor(nullptr);
	}
}

AParkLinkSensorBase* UParkLinkSubsystem::FindSensor(const FString& DeviceId) const
{
	const TWeakObjectPtr<AParkLinkSensorBase>* Found = Sensors.Find(DeviceId);
	return Found ? Found->Get() : nullptr;
}

void UParkLinkSubsystem::SelectSensor(AParkLinkSensorBase* Sensor)
{
	AParkLinkSensorBase* Previous = SelectedSensor.Get();
	if (Previous == Sensor)
	{
		return;
	}
	SelectedSensor = Sensor;
	if (Previous)
	{
		Previous->SetSelected(false);
	}
	if (Sensor)
	{
		Sensor->SetSelected(true);
	}
	OnSensorSelected.Broadcast(Sensor);
}

TArray<AParkLinkSensorBase*> UParkLinkSubsystem::GetSensors() const
{
	TArray<AParkLinkSensorBase*> Out;
	Out.Reserve(Sensors.Num());
	for (const TPair<FString, TWeakObjectPtr<AParkLinkSensorBase>>& Pair : Sensors)
	{
		if (AParkLinkSensorBase* Sensor = Pair.Value.Get())
		{
			Out.Add(Sensor);
		}
	}
	return Out;
}
