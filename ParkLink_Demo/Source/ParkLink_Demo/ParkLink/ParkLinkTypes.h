// ParkLink - data types mirroring the bridge's normalized JSON message.

#pragma once

#include "CoreMinimal.h"
#include "ParkLinkTypes.generated.h"

class FJsonObject;

/** Device type names as sent by the bridge ("type" field). */
namespace ParkLinkDeviceTypes
{
	inline const FString ParkingBay = TEXT("parking_bay");
	inline const FString LprCamera = TEXT("lpr_camera");
	inline const FString Cctv = TEXT("cctv");
	inline const FString CoSensor = TEXT("co_sensor");
	inline const FString PanicButton = TEXT("panic_button");
	inline const FString BarrierGate = TEXT("barrier_gate");
}

/**
 * One device, exactly as the bridge sends it:
 * { "deviceId", "type", "zone", "floor", "status", "value": {...}, "timestamp" }
 */
USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkDeviceState
{
	GENERATED_BODY()

	/** e.g. "B1-BAY-045". Matches the actor's DeviceId in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString DeviceId;

	/** parking_bay | lpr_camera | cctv | co_sensor | panic_button | barrier_gate */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Type;

	/** e.g. "B1-ZoneC" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Zone;

	/** e.g. "B1" */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Floor;

	/** free | occupied (bays), ok | warning | alarm (sensors), online | offline */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Status;

	/** Every field of "value" as text, e.g. Values["plate"] = "LEA-1234", Values["ppm"] = "12.3". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	TMap<FString, FString> Values;

	/** ISO-8601 UTC time of the reading. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Timestamp;

	// ---- Convenience fields, filled from Values when present ----

	/** Bays: plate of the parked car. LPR: last plate read. Gates: last plate through. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Plate;

	/** Bays: when the car parked (ISO-8601), empty when free. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Since;

	/** CO sensors: reading in ppm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	float Ppm = 0.f;

	bool IsValid() const { return !DeviceId.IsEmpty(); }
	bool IsOccupied() const { return Status == TEXT("occupied"); }
	bool IsAlarm() const { return Status == TEXT("alarm"); }
	FString GetValue(const FString& Key) const
	{
		const FString* Found = Values.Find(Key);
		return Found ? *Found : FString();
	}

	/** Fill from a parsed JSON object. Returns false if deviceId is missing. */
	bool FromJson(const TSharedPtr<FJsonObject>& Json);
};

/** An alarm raised (or cleared) by the bridge rules. */
USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkAlarm
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString DeviceId;

	/** co_high | panic | overstay */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Reason;

	/** Human-readable text, e.g. "CO 125 ppm at B1-CO-002 (B1-ZoneB)". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Message;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Timestamp;

	/** Device state at the moment of the alarm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FParkLinkDeviceState Device;

	FString GetKey() const { return DeviceId + TEXT("|") + Reason; }
	bool FromJson(const TSharedPtr<FJsonObject>& Json);
};

/** Free / occupied counts for one floor. */
USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkFloorSummary
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString Floor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	int32 Total = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	int32 Free = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ParkLink")
	int32 Occupied = 0;
};
