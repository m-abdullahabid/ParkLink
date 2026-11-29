// ParkLink - first-person walker for moving inside the building (walk mode).
//   WASD move, mouse look, Shift run, Space jump, Left click: select the device in the crosshair.
//   Walks on slabs and ramps (CharacterMovement), collides with walls, columns and cars.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "ParkLinkWalker.generated.h"

class AParkLinkSensorBase;
class UCameraComponent;

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AParkLinkWalker();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Walker")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	float WalkSpeed = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	float RunSpeed = 1100.f;

	/** Degrees per mouse unit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	float LookSensitivity = 0.8f;

	/** How far the crosshair can pick devices. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	float InteractDistance = 2500.f;

	/** Walk forward on its own with a gentle look-around (demo tour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	bool bAutoWalk = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Walker")
	float AutoWalkSpeed = 280.f;

	/** Start / stop auto-walking straight along DirectionYaw (the camera still looks around gently). */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Walker")
	void SetAutoWalk(bool bEnable, float DirectionYaw);

	/** Device under the crosshair (for the HUD tooltip). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Walker")
	AParkLinkSensorBase* GetLookedAtSensor() const { return LookedAt.Get(); }

	virtual void Tick(float DeltaSeconds) override;

protected:
	void HandleInput(float DeltaSeconds);
	void UpdateLookAt();

	TWeakObjectPtr<AParkLinkSensorBase> LookedAt;
	float AutoWalkTime = 0.f;
	float AutoWalkYaw = 0.f;
};
