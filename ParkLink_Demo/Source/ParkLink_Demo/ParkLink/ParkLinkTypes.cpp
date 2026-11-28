// ParkLink - JSON parsing for the data types.

#include "ParkLinkTypes.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"

namespace
{
	FString JsonValueToString(const TSharedPtr<FJsonValue>& Value)
	{
		if (!Value.IsValid())
		{
			return FString();
		}
		switch (Value->Type)
		{
		case EJson::String:
			return Value->AsString();
		case EJson::Number:
		{
			const double Number = Value->AsNumber();
			return FMath::IsNearlyEqual(Number, FMath::RoundToDouble(Number))
				? FString::Printf(TEXT("%lld"), static_cast<int64>(Number))
				: FString::SanitizeFloat(Number);
		}
		case EJson::Boolean:
			return Value->AsBool() ? TEXT("true") : TEXT("false");
		default:
			return FString(); // null, arrays and nested objects are not flattened
		}
	}

	FString GetStringField(const TSharedPtr<FJsonObject>& Json, const TCHAR* Field)
	{
		FString Out;
		Json->TryGetStringField(Field, Out);
		return Out;
	}
}

bool FParkLinkDeviceState::FromJson(const TSharedPtr<FJsonObject>& Json)
{
	if (!Json.IsValid())
	{
		return false;
	}

	DeviceId = GetStringField(Json, TEXT("deviceId"));
	Type = GetStringField(Json, TEXT("type"));
	Zone = GetStringField(Json, TEXT("zone"));
	Floor = GetStringField(Json, TEXT("floor"));
	Status = GetStringField(Json, TEXT("status"));
	Timestamp = GetStringField(Json, TEXT("timestamp"));
	if (Floor.IsEmpty())
	{
		DeviceId.Split(TEXT("-"), &Floor, nullptr);
	}

	Values.Reset();
	const TSharedPtr<FJsonObject>* ValueObject = nullptr;
	if (Json->TryGetObjectField(TEXT("value"), ValueObject) && ValueObject && ValueObject->IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*ValueObject)->Values)
		{
			Values.Add(Pair.Key, JsonValueToString(Pair.Value));
		}
	}

	Plate = GetValue(TEXT("plate"));
	if (Plate.IsEmpty())
	{
		Plate = GetValue(TEXT("lastPlate"));
	}
	Since = GetValue(TEXT("since"));
	Ppm = FCString::Atof(*GetValue(TEXT("ppm")));

	return !DeviceId.IsEmpty();
}

bool FParkLinkAlarm::FromJson(const TSharedPtr<FJsonObject>& Json)
{
	if (!Device.FromJson(Json))
	{
		return false;
	}
	DeviceId = Device.DeviceId;
	Reason = GetStringField(Json, TEXT("reason"));
	Message = GetStringField(Json, TEXT("message"));
	Timestamp = GetStringField(Json, TEXT("timestamp"));
	return true;
}
