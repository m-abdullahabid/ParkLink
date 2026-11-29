// ParkLink - base class for every device actor in the level.

#include "ParkLinkSensorBase.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "ParkLinkLog.h"
#include "ParkLinkSubsystem.h"

namespace ParkLinkAssets
{
	const TCHAR* BasicMaterial = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
	const TCHAR* EmissiveMaterial = TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial");
	const TCHAR* Sphere = TEXT("/Engine/BasicShapes/Sphere.Sphere");
}

AParkLinkSensorBase::AParkLinkSensorBase()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false; // only ticks while pulsing

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	StatusLamp = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StatusLamp"));
	StatusLamp->SetupAttachment(Root);
	StatusLamp->SetStaticMesh(LoadEngineMesh(ParkLinkAssets::Sphere));
	StatusLamp->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	StatusLamp->SetRelativeScale3D(FVector(0.25f));
	StatusLamp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	StatusLamp->SetCastShadow(false);

	StatusLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StatusLight"));
	StatusLight->SetupAttachment(StatusLamp);
	StatusLight->SetIntensity(StatusLightIntensity);
	StatusLight->SetAttenuationRadius(300.f);
	StatusLight->SetCastShadows(false);
	StatusLight->SetLightColor(UnknownColor);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(Root);
	Label->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextBottom);
	Label->SetWorldSize(40.f);
	Label->SetTextRenderColor(FColor::White);
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Label->SetCastShadow(false);
	// Rotation is set in world space every frame to face the camera (see FaceCamera).
	Label->SetUsingAbsoluteRotation(true);

	AlarmPulse = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AlarmPulse"));
	AlarmPulse->SetupAttachment(Root);
	AlarmPulse->SetStaticMesh(LoadEngineMesh(ParkLinkAssets::Sphere));
	AlarmPulse->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AlarmPulse->SetCastShadow(false);
	AlarmPulse->SetVisibility(false);
	AlarmPulse->SetUsingAbsoluteScale(true);
	if (UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ParkLink/Materials/M_PL_GlowTranslucent.M_PL_GlowTranslucent"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		AlarmPulse->SetMaterial(0, Glow);
	}

	ColorMaterial = LoadObject<UMaterialInterface>(nullptr, ParkLinkAssets::BasicMaterial);
	LampMaterial = LoadObject<UMaterialInterface>(nullptr, ParkLinkAssets::EmissiveMaterial);
}

UStaticMesh* AParkLinkSensorBase::LoadEngineMesh(const TCHAR* Path)
{
	return LoadObject<UStaticMesh>(nullptr, Path);
}

void AParkLinkSensorBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Editor preview: show the ID and the "unknown" colour.
	RefreshVisuals();
}

void AParkLinkSensorBase::BeginPlay()
{
	Super::BeginPlay();
	RefreshVisuals();

	if (DeviceId.IsEmpty())
	{
		UE_LOG(LogParkLink, Warning, TEXT("%s has no DeviceId - it will not receive data"), *GetName());
		return;
	}
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->RegisterSensor(this);
	}
}

void AParkLinkSensorBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->UnregisterSensor(this);
	}
	Super::EndPlay(EndPlayReason);
}

// ----------------------------------------------------------------------- data in

void AParkLinkSensorBase::ApplyDeviceState(const FParkLinkDeviceState& State)
{
	CurrentState = State;
	bHasState = true;
	OnDataReceived(State);
}

void AParkLinkSensorBase::ApplyAlarm(const FParkLinkAlarm& Alarm, bool bCleared)
{
	if (bCleared)
	{
		ActiveAlarms.Remove(Alarm.Reason);
		OnAlarmCleared(Alarm);
	}
	else
	{
		ActiveAlarms.Add(Alarm.Reason, Alarm);
		OnAlarm(Alarm);
	}
}

void AParkLinkSensorBase::OnDataReceived_Implementation(const FParkLinkDeviceState& State)
{
	RefreshVisuals();
}

void AParkLinkSensorBase::OnAlarm_Implementation(const FParkLinkAlarm& Alarm)
{
	RefreshVisuals();
}

void AParkLinkSensorBase::OnAlarmCleared_Implementation(const FParkLinkAlarm& Alarm)
{
	RefreshVisuals();
}

// ----------------------------------------------------------------------- visuals

FLinearColor AParkLinkSensorBase::GetStatusColor() const
{
	if (IsInAlarm())
	{
		return AlarmColor;
	}
	if (!bHasState)
	{
		return UnknownColor;
	}
	const FString& Status = CurrentState.Status;
	if (Status == TEXT("alarm"))
	{
		return AlarmColor;
	}
	if (Status == TEXT("warning"))
	{
		return WarningColor;
	}
	if (Status == TEXT("offline"))
	{
		return UnknownColor;
	}
	return OkColor;
}

FString AParkLinkSensorBase::GetLabelText() const
{
	return DeviceId;
}

void AParkLinkSensorBase::RefreshVisuals()
{
	const bool bAlarm = IsInAlarm() || (bHasState && CurrentState.IsAlarm());
	SetStatusColor(GetStatusColor(), bAlarm);
	if (Label)
	{
		Label->SetText(FText::FromString(GetLabelText()));
	}
}

void AParkLinkSensorBase::SetStatusColor(FLinearColor Color, bool bPulse)
{
	CurrentStatusColor = Color;
	bPulsing = bPulse;
	if (StatusLight)
	{
		StatusLight->SetLightColor(Color);
		StatusLight->SetIntensity(StatusLightIntensity);
	}
	if (StatusLamp)
	{
		SetMeshColor(StatusLamp, Color, true);
	}
	if (!bPulse && AlarmPulse)
	{
		AlarmPulse->SetVisibility(false);
	}
	if (!bPulse && StatusLamp)
	{
		StatusLamp->SetRelativeScale3D(FVector(0.25f));
		if (StatusLight)
		{
			StatusLight->SetAttenuationRadius(300.f);
		}
	}
	UpdateTickEnabled();
}

void AParkLinkSensorBase::UpdateTickEnabled()
{
	// Never tick in the editor preview.
	const UWorld* World = GetWorld();
	SetActorTickEnabled(NeedsTick() && World && World->IsGameWorld());
}

void AParkLinkSensorBase::SetMeshColor(UPrimitiveComponent* Mesh, FLinearColor Color, bool bUseLampMaterial)
{
	if (!Mesh)
	{
		return;
	}
	UMaterialInterface* Base = bUseLampMaterial && LampMaterial ? LampMaterial.Get() : ColorMaterial.Get();
	if (!Base)
	{
		return;
	}
	TObjectPtr<UMaterialInstanceDynamic>* Existing = DynamicMaterials.Find(Mesh);
	UMaterialInstanceDynamic* Dynamic = Existing ? Existing->Get() : nullptr;
	if (!Dynamic || Dynamic->Parent != Base || Mesh->GetMaterial(0) != Dynamic)
	{
		Dynamic = UMaterialInstanceDynamic::Create(Base, this);
		for (int32 Index = 0; Index < FMath::Max(1, Mesh->GetNumMaterials()); ++Index)
		{
			Mesh->SetMaterial(Index, Dynamic);
		}
		DynamicMaterials.Add(Mesh, Dynamic);
	}
	Dynamic->SetVectorParameterValue(ColorParameterName, Color);
}

void AParkLinkSensorBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!NeedsTick())
	{
		SetActorTickEnabled(false);
		return;
	}
	if (!bPulsing)
	{
		return;
	}
	PulseTime += DeltaSeconds;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(PulseTime * AlarmPulseSpeed); // 0..1
	if (StatusLight)
	{
		StatusLight->SetIntensity(StatusLightIntensity * (1.f + 4.f * Pulse));
		StatusLight->SetAttenuationRadius(300.f + 500.f * Pulse);
	}
	if (StatusLamp)
	{
		StatusLamp->SetRelativeScale3D(FVector(0.25f * (1.f + 0.5f * Pulse)));
	}
	UpdateAlarmPulse(DeltaSeconds);
}

// ------------------------------------------------------------------- interaction

void AParkLinkSensorBase::NotifyActorOnClicked(FKey ButtonPressed)
{
	Super::NotifyActorOnClicked(ButtonPressed);
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->SelectSensor(bSelected ? nullptr : this); // click again to deselect
	}
}

void AParkLinkSensorBase::NotifyActorBeginCursorOver()
{
	Super::NotifyActorBeginCursorOver();
	bHovered = true;
	OnHoverChanged(true);
}

void AParkLinkSensorBase::NotifyActorEndCursorOver()
{
	Super::NotifyActorEndCursorOver();
	bHovered = false;
	OnHoverChanged(false);
}

void AParkLinkSensorBase::SetSelected(bool bNewSelected)
{
	bSelected = bNewSelected;
	OnSelectedChanged(bNewSelected);
}

void AParkLinkSensorBase::OnHoverChanged_Implementation(bool bNowHovered)
{
	LabelHoverBoost = (bNowHovered || bSelected) ? 1.4f : 1.f;
	if (Label)
	{
		Label->SetTextRenderColor(bNowHovered || bSelected ? FColor(255, 220, 80) : FColor::White);
	}
}

void AParkLinkSensorBase::OnSelectedChanged_Implementation(bool bNewSelected)
{
	OnHoverChanged_Implementation(bHovered);
}

FText AParkLinkSensorBase::GetInfoText_Implementation() const
{
	TArray<FString> Lines;
	Lines.Add(DeviceId);
	if (!bHasState)
	{
		Lines.Add(TEXT("No data yet"));
		return FText::FromString(FString::Join(Lines, TEXT("\n")));
	}
	Lines.Add(FString::Printf(TEXT("Type: %s   Zone: %s"), *CurrentState.Type, *CurrentState.Zone));
	Lines.Add(FString::Printf(TEXT("Status: %s"), *CurrentState.Status.ToUpper()));

	TArray<FString> Keys;
	CurrentState.Values.GetKeys(Keys);
	Keys.Sort();
	for (const FString& Key : Keys)
	{
		const FString& Value = CurrentState.Values[Key];
		if (!Value.IsEmpty())
		{
			Lines.Add(FString::Printf(TEXT("%s: %s"), *Key, *Value));
		}
	}
	for (const TPair<FString, FParkLinkAlarm>& Pair : ActiveAlarms)
	{
		Lines.Add(FString::Printf(TEXT("ALARM: %s"), *Pair.Value.Message));
	}
	Lines.Add(FString::Printf(TEXT("Updated: %s"), *CurrentState.Timestamp));
	return FText::FromString(FString::Join(Lines, TEXT("\n")));
}

FVector AParkLinkSensorBase::GetFocusLocation_Implementation() const
{
	return GetActorLocation();
}

void AParkLinkSensorBase::SetLabelsVisible(bool bVisible)
{
	bLabelsVisible = bVisible;
	if (Label)
	{
		Label->SetVisibility(bVisible);
	}
}

float AParkLinkSensorBase::OrientLabel(UTextRenderComponent* Text, const FVector& CameraLocation, float BaseSize) const
{
	const FVector ToCamera = CameraLocation - Text->GetComponentLocation();
	const float Distance = ToCamera.Size();
	// Text renders facing +X, so point +X at the camera.
	Text->SetWorldRotation(ToCamera.Rotation());
	const float Scale = FMath::Clamp(Distance / FMath::Max(1.f, LabelScaleStartDistance), 1.f, FMath::Max(1.f, LabelMaxScale));
	Text->SetWorldSize(BaseSize * Scale * LabelHoverBoost);
	return Distance;
}

FString AParkLinkSensorBase::GetFloorId() const
{
	FString Floor;
	return DeviceId.Split(TEXT("-"), &Floor, nullptr) ? Floor : FString();
}

void AParkLinkSensorBase::FaceCamera(const FVector& CameraLocation, float MaxDistance, bool bOnShownFloor)
{
	if (!Label || IsHidden())
	{
		return;
	}
	const float Distance = OrientLabel(Label, CameraLocation, LabelWorldSize);
	const bool bInRange = MaxDistance <= 0.f || Distance <= MaxDistance || bSelected || bHovered;
	const bool bShow = bLabelsVisible && bInRange && bOnShownFloor;
	if (Label->IsVisible() != bShow)
	{
		Label->SetVisibility(bShow);
	}
}

void AParkLinkSensorBase::UpdateAlarmPulse(float DeltaSeconds)
{
	if (!AlarmPulse)
	{
		return;
	}
	const bool bShow = bShowAlarmPulse && bPulsing && IsInAlarm();
	if (!bShow)
	{
		if (AlarmPulse->IsVisible())
		{
			AlarmPulse->SetVisibility(false);
		}
		return;
	}
	if (!AlarmPulseMaterial)
	{
		if (UMaterialInterface* Base = AlarmPulse->GetMaterial(0))
		{
			AlarmPulseMaterial = UMaterialInstanceDynamic::Create(Base, this);
			AlarmPulse->SetMaterial(0, AlarmPulseMaterial);
		}
	}
	// Expanding wave: grows from the lamp to AlarmPulseRadius while fading out, then restarts.
	const float Phase = FMath::Fmod(PulseTime, FMath::Max(0.2f, AlarmPulsePeriod)) / FMath::Max(0.2f, AlarmPulsePeriod);
	const float Radius = FMath::Lerp(40.f, AlarmPulseRadius, FMath::Sqrt(Phase));
	AlarmPulse->SetWorldLocation(StatusLamp ? StatusLamp->GetComponentLocation() : GetActorLocation());
	AlarmPulse->SetWorldScale3D(FVector(Radius / 50.f)); // engine sphere radius is 50 cm
	if (AlarmPulseMaterial)
	{
		AlarmPulseMaterial->SetVectorParameterValue(TEXT("Color"), AlarmColor);
		AlarmPulseMaterial->SetScalarParameterValue(TEXT("Opacity"), 0.85f * (1.f - Phase));
	}
	if (!AlarmPulse->IsVisible())
	{
		AlarmPulse->SetVisibility(true);
	}
}
