// ParkLink - base class for every device actor in the level.
//
// Set DeviceId (e.g. "B1-BAY-045") and the actor receives that device's live data.
// Logic lives here in C++; Blueprint children override the On... events for visuals.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ParkLinkTypes.h"
#include "ParkLinkSensorBase.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class USceneComponent;
class UStaticMeshComponent;
class UTextRenderComponent;

UCLASS(Abstract, Blueprintable)
class PARKLINK_DEMO_API AParkLinkSensorBase : public AActor
{
	GENERATED_BODY()

public:
	AParkLinkSensorBase();

	/** Must match the bridge device ID, e.g. "B1-BAY-045", "B1-CO-002", "GF-GATE-IN". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FString DeviceId;

	/** Latest data from the bridge. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ParkLink")
	FParkLinkDeviceState CurrentState;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ParkLink")
	bool bHasState = false;

	/** Active alarms on this device (reason -> alarm). */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "ParkLink")
	TMap<FString, FParkLinkAlarm> ActiveAlarms;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsInAlarm() const { return ActiveAlarms.Num() > 0; }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsSelected() const { return bSelected; }

	// --------------------------------------------------------------- visuals

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<USceneComponent> Root;

	/** Small status lamp; its colour follows the device status. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> StatusLamp;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UPointLightComponent> StatusLight;

	/** Floating text above the device. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UTextRenderComponent> Label;

	/** Translucent sphere that expands and fades around the device while it is in alarm. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> AlarmPulse;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	bool bShowAlarmPulse = true;

	/** Radius (cm) the pulse grows to. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float AlarmPulseRadius = 450.f;

	/** Seconds per pulse wave. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float AlarmPulsePeriod = 1.6f;

	/** Material for coloured parts. Needs a vector parameter named ColorParameterName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	TObjectPtr<UMaterialInterface> ColorMaterial;

	/** Glowing material for the status lamp. Needs a vector parameter named ColorParameterName. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	TObjectPtr<UMaterialInterface> LampMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FName ColorParameterName = TEXT("Color");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor OkColor = FLinearColor(0.05f, 0.8f, 0.25f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor WarningColor = FLinearColor(1.0f, 0.55f, 0.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor AlarmColor = FLinearColor(1.0f, 0.02f, 0.02f);

	/** Shown until the first data arrives, and when the device is offline. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor UnknownColor = FLinearColor(0.25f, 0.25f, 0.3f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float StatusLightIntensity = 3000.f;

	/** The lamp and light pulse while the device is in alarm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float AlarmPulseSpeed = 4.f;

	/** Set the lamp/light colour. Call from Blueprint to drive custom visuals too. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetStatusColor(FLinearColor Color, bool bPulse = false);

	/** Colour any mesh component with ColorMaterial (creates the dynamic material on first use). */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetMeshColor(UPrimitiveComponent* Mesh, FLinearColor Color, bool bUseLampMaterial = false);

	// -------------------------------------------------------- Blueprint events

	/** New data for this device. Default: updates the status lamp. Override in BP for visuals. */
	UFUNCTION(BlueprintNativeEvent, Category = "ParkLink")
	void OnDataReceived(const FParkLinkDeviceState& State);

	UFUNCTION(BlueprintNativeEvent, Category = "ParkLink")
	void OnAlarm(const FParkLinkAlarm& Alarm);

	UFUNCTION(BlueprintNativeEvent, Category = "ParkLink")
	void OnAlarmCleared(const FParkLinkAlarm& Alarm);

	UFUNCTION(BlueprintNativeEvent, Category = "ParkLink")
	void OnHoverChanged(bool bNowHovered);

	UFUNCTION(BlueprintNativeEvent, Category = "ParkLink")
	void OnSelectedChanged(bool bNewSelected);

	/** Multi-line text for the info panel. Override to add device-specific lines. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ParkLink")
	FText GetInfoText() const;

	/** Show / hide the floating labels. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	virtual void SetLabelsVisible(bool bVisible);

	/** Label text height (cm) when the camera is close. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Labels")
	float LabelWorldSize = 40.f;

	/** Labels grow with camera distance (to stay readable) up to this factor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Labels")
	float LabelMaxScale = 3.f;

	/** Distance (cm) at which labels start growing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Labels")
	float LabelScaleStartDistance = 1200.f;

	/** Turn the labels towards the camera and size them for its distance. MaxDistance > 0 hides labels further away;
	 *  bOnShownFloor = false hides them (devices on other floors). Called every frame by AParkLinkPlayerController. */
	virtual void FaceCamera(const FVector& CameraLocation, float MaxDistance, bool bOnShownFloor = true);

	/** Floor prefix of DeviceId ("B1-BAY-001" -> "B1"). */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetFloorId() const;

	/** Point the camera at this (world location). */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "ParkLink")
	FVector GetFocusLocation() const;

	// -------------------------------------------------- called by the subsystem

	void ApplyDeviceState(const FParkLinkDeviceState& State);
	void ApplyAlarm(const FParkLinkAlarm& Alarm, bool bCleared);
	void SetSelected(bool bNewSelected);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void NotifyActorOnClicked(FKey ButtonPressed) override;
	virtual void NotifyActorBeginCursorOver() override;
	virtual void NotifyActorEndCursorOver() override;

	/** Colour for the current status + alarms. Children override for their own status words. */
	virtual FLinearColor GetStatusColor() const;

	/** Re-apply visuals from CurrentState (called on data, alarm and alarm-cleared). */
	virtual void RefreshVisuals();

	/** Text shown on the floating label (default: DeviceId). */
	virtual FString GetLabelText() const;

	static UStaticMesh* LoadEngineMesh(const TCHAR* Path);

	/** Ticking is off unless something animates. Children add their own animations here. */
	virtual bool NeedsTick() const { return bPulsing; }
	void UpdateTickEnabled();

	bool bSelected = false;
	bool bHovered = false;
	bool bLabelsVisible = true;
	float LabelHoverBoost = 1.f;

	/** Rotate one text component to face the camera and scale it for distance. Returns the distance. */
	float OrientLabel(UTextRenderComponent* Text, const FVector& CameraLocation, float BaseSize) const;
	bool bPulsing = false;
	FLinearColor CurrentStatusColor = FLinearColor::Gray;
	float PulseTime = 0.f;

	UPROPERTY(Transient)
	TMap<TObjectPtr<UPrimitiveComponent>, TObjectPtr<UMaterialInstanceDynamic>> DynamicMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AlarmPulseMaterial;

	void UpdateAlarmPulse(float DeltaSeconds);
};
