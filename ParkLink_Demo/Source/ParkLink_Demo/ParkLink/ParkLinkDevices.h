// ParkLink - the smaller device actors: CO sensor, CCTV, panic button, barrier gate, LPR camera.
// All are simple placeholder visuals built from engine shapes. Make a Blueprint child to restyle.

#pragma once

#include "CoreMinimal.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkDevices.generated.h"

/** CO sensor: ok (green) / warning (amber) / alarm (red, pulsing). Label shows ppm. */
UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkCOSensor : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkCOSensor();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	float GetPpm() const { return CurrentState.Ppm; }

protected:
	virtual FString GetLabelText() const override;
	virtual void RefreshVisuals() override;
};

/** CCTV camera. Holds the stream URLs for the Day 3 video panel. */
UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkCCTV : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkCCTV();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Lens;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetHlsUrl() const { return CurrentState.GetValue(TEXT("hlsUrl")); }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetRtspUrl() const { return CurrentState.GetValue(TEXT("rtspUrl")); }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetWebRtcUrl() const { return CurrentState.GetValue(TEXT("webrtcUrl")); }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsOnline() const { return bHasState && CurrentState.Status == TEXT("online"); }

protected:
	virtual void RefreshVisuals() override;
};

/** Panic button on a post. Pulses red while pressed. */
UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkPanicButton : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkPanicButton();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Post;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Box;

protected:
	virtual void RefreshVisuals() override;
};

/** Barrier gate: the arm swings up when "state" is "open". */
UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkBarrierGate : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkBarrierGate();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Housing;

	/** Rotates around its root (the hinge). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<USceneComponent> ArmPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Arm;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Gate")
	float ArmLength = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Gate")
	float OpenAngle = 80.f;

	/** Degrees per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Gate")
	float ArmSpeed = 120.f;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsOpen() const { return CurrentState.GetValue(TEXT("state")) == TEXT("open"); }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void RefreshVisuals() override;
	virtual FString GetLabelText() const override;
	virtual bool NeedsTick() const override;

	float ArmAngle = 0.f;
	float ArmTarget = 0.f;
};

/** Number-plate camera at a gate. Flashes and shows the plate on each read. */
UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkLPRCamera : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkLPRCamera();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Pole;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float FlashSeconds = 0.6f;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetLastPlate() const { return CurrentState.GetValue(TEXT("plate")); }

	/** "in" or "out". */
	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetLastDirection() const { return CurrentState.GetValue(TEXT("direction")); }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void RefreshVisuals() override;
	virtual FString GetLabelText() const override;
	virtual bool NeedsTick() const override;

	FString LastReadAt;
	float FlashRemaining = 0.f;
};
