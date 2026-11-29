// ParkLink - first-person walker for moving inside the building.

#include "ParkLinkWalker.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "ParkLinkPlayerController.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"

AParkLinkWalker::AParkLinkWalker()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, 70.f)); // ~1.6 m eye height
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = WalkSpeed;
	Move->BrakingDecelerationWalking = 2500.f;
	Move->GroundFriction = 10.f;
	Move->SetWalkableFloorAngle(30.f); // ramps are ~9 degrees
	Move->MaxStepHeight = 35.f;
	Move->JumpZVelocity = 380.f;
	Move->AirControl = 0.3f;

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void AParkLinkWalker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HandleInput(DeltaSeconds);
	UpdateLookAt();
}

void AParkLinkWalker::HandleInput(float DeltaSeconds)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC)
	{
		return;
	}
	if (const AParkLinkPlayerController* ParkLinkPC = Cast<AParkLinkPlayerController>(PC); ParkLinkPC && ParkLinkPC->IsTypingPlate())
	{
		return; // keyboard is typing a plate
	}

	// Mouse look: edit the control rotation directly (independent of legacy input scales).
	float MouseX = 0.f, MouseY = 0.f;
	PC->GetInputMouseDelta(MouseX, MouseY);
	FRotator Control = PC->GetControlRotation();
	Control.Yaw += MouseX * LookSensitivity;
	Control.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Control.Pitch + MouseY * LookSensitivity), -80.f, 80.f);
	Control.Roll = 0.f;
	PC->SetControlRotation(Control);

	// Movement relative to where we look (flat).
	const FRotator YawRot(0.f, Control.Yaw, 0.f);
	const FVector Forward = YawRot.RotateVector(FVector::ForwardVector);
	const FVector Right = YawRot.RotateVector(FVector::RightVector);
	FVector2D Input = FVector2D::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) { Input.X += 1.f; }
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) { Input.X -= 1.f; }
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) { Input.Y += 1.f; }
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) { Input.Y -= 1.f; }
	if (!Input.IsNearlyZero())
	{
		AddMovementInput((Forward * Input.X + Right * Input.Y).GetSafeNormal(), 1.f);
	}

	const bool bRun = PC->IsInputKeyDown(EKeys::LeftShift) || PC->IsInputKeyDown(EKeys::RightShift);
	GetCharacterMovement()->MaxWalkSpeed = bAutoWalk ? AutoWalkSpeed : (bRun ? RunSpeed : WalkSpeed);
	if (bAutoWalk)
	{
		AutoWalkTime += DeltaSeconds;
		// Walk dead straight down the aisle; only the view sweeps left / right.
		FRotator Look = PC->GetControlRotation();
		const float TargetYaw = AutoWalkYaw + FMath::Sin(AutoWalkTime * 0.45f) * 22.f;
		Look.Yaw = FMath::FInterpTo(Look.Yaw, Look.Yaw + FRotator::NormalizeAxis(TargetYaw - Look.Yaw), DeltaSeconds, 2.f);
		Look.Pitch = FMath::FInterpTo(FRotator::NormalizeAxis(Look.Pitch), -6.f, DeltaSeconds, 1.5f);
		PC->SetControlRotation(Look);
		AddMovementInput(FRotator(0.f, AutoWalkYaw, 0.f).RotateVector(FVector::ForwardVector), 1.f);
	}

	if (PC->WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		Jump();
	}

	// Left click: select the device in the crosshair (or clear the selection).
	if (PC->WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
		{
			AParkLinkSensorBase* Target = LookedAt.Get();
			Subsystem->SelectSensor(Target && Target != Subsystem->GetSelectedSensor() ? Target : nullptr);
		}
	}
}

void AParkLinkWalker::UpdateLookAt()
{
	LookedAt.Reset();
	UWorld* World = GetWorld();
	if (!World || !Camera)
	{
		return;
	}
	const FVector Start = Camera->GetComponentLocation();
	const FVector End = Start + Camera->GetForwardVector() * InteractDistance;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ParkLinkWalkerLook), false, this);
	FHitResult Hit;
	if (World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
	{
		LookedAt = Cast<AParkLinkSensorBase>(Hit.GetActor());
	}
}

void AParkLinkWalker::SetAutoWalk(bool bEnable, float DirectionYaw)
{
	bAutoWalk = bEnable;
	AutoWalkYaw = DirectionYaw;
	AutoWalkTime = 0.f;
}
