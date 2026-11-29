// ParkLink - orbit camera for viewing the twin.
//   WASD / arrows: pan    Q / E: rotate    Mouse wheel: zoom
//   Right mouse drag: rotate + tilt         Middle mouse drag: pan
//   F: focus selected device                Home: overview of the shown floor

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "ParkLinkCameraPawn.generated.h"

class AParkLinkSensorBase;
class UCameraComponent;
class USpringArmComponent;

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkCameraPawn : public APawn
{
	GENERATED_BODY()

public:
	AParkLinkCameraPawn();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Camera")
	TObjectPtr<USceneComponent> Focus;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Camera")
	TObjectPtr<USpringArmComponent> SpringArm;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Camera")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float MinDistance = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float MaxDistance = 20000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float MinPitch = -88.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float MaxPitch = -15.f;

	/** Pan speed as a fraction of the zoom distance per second. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float PanSpeed = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float RotateSpeed = 90.f;

	/** Degrees per pixel of right-mouse drag. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float MouseRotateSpeed = 0.25f;

	/** Zoom step per wheel notch (fraction of distance). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float ZoomStep = 0.15f;

	/** Camera distance when flying to a clicked device. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float FocusDistance = 2200.f;

	/** Fly to the device when it is clicked. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	bool bFlyToSelection = true;

	/** Smoothly move the camera to look at a point. Distance <= 0 keeps the current zoom. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Camera")
	void FlyTo(FVector Location, float Distance = -1.f, float Duration = 1.0f);

	UFUNCTION(BlueprintCallable, Category = "ParkLink|Camera")
	void FlyToSensor(AParkLinkSensorBase* Sensor, float Duration = 1.0f);

	/** Frame the floor that is currently shown. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Camera")
	void FlyToOverview(float Duration = 1.0f);

	/** Orbit yaw of the camera (the actor itself never rotates). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Camera")
	float GetViewYaw() const { return Yaw; }

	UFUNCTION(BlueprintCallable, Category = "ParkLink|Camera")
	void SetViewYaw(float NewYaw) { Yaw = NewYaw; }

	/** Slowly circle the focus point (demo tour / idle showcase). Any pan/zoom input stops it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	bool bAutoOrbit = false;

	/** Degrees per second while auto-orbiting. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Camera")
	float AutoOrbitSpeed = 5.f;

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleSensorSelected(AParkLinkSensorBase* Sensor);

	void HandleInput(float DeltaSeconds);
	void ApplyView();

	float Yaw = 0.f; // look along +X: floors side by side across the screen, entrance in front
	float Pitch = -55.f;
	float Distance = 9000.f;

	// Fly-to animation
	bool bFlying = false;
	float FlyAlpha = 0.f;
	float FlyDuration = 1.f;
	FVector FlyFromLocation = FVector::ZeroVector;
	FVector FlyToLocation = FVector::ZeroVector;
	float FlyFromDistance = 0.f;
	float FlyToDistance = 0.f;

	FVector2D LastMousePosition = FVector2D::ZeroVector;
	bool bHasLastMouse = false;
	FVector OverviewLocation = FVector::ZeroVector;
	float OverviewDistance = 9000.f;
};
