// ParkLink - orbit camera for viewing the twin.

#include "ParkLinkCameraPawn.h"

#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "InputCoreTypes.h"
#include "ParkLinkLayoutBuilder.h"
#include "ParkLinkPlayerController.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"

AParkLinkCameraPawn::AParkLinkCameraPawn()
{
	PrimaryActorTick.bCanEverTick = true;

	Focus = CreateDefaultSubobject<USceneComponent>(TEXT("Focus"));
	SetRootComponent(Focus);

	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(Focus);
	SpringArm->bDoCollisionTest = false;
	SpringArm->bUsePawnControlRotation = false;
	SpringArm->bEnableCameraLag = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->SetFieldOfView(60.f);

	AutoPossessPlayer = EAutoReceiveInput::Disabled;
}

void AParkLinkCameraPawn::BeginPlay()
{
	Super::BeginPlay();

	// Frame one floor of the building (works even before the builder has spawned anything).
	FBox Bounds(ForceInit);
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	if (Builder)
	{
		Bounds += Builder->GetLayoutBounds();
	}
	for (TActorIterator<AParkLinkSensorBase> It(GetWorld()); It; ++It)
	{
		Bounds += It->GetActorLocation();
	}
	if (Bounds.IsValid)
	{
		const float Extent = FMath::Max(Bounds.GetExtent().X, Bounds.GetExtent().Y);
		OverviewDistance = FMath::Clamp(Extent * 2.4f, MinDistance, MaxDistance);
		OverviewLocation = FVector(Bounds.GetCenter().X, Bounds.GetCenter().Y, Bounds.Min.Z);
	}
	else
	{
		OverviewLocation = GetActorLocation();
	}
	if (Builder)
	{
		const TArray<FString> Floors = Builder->GetFloorIdsBottomToTop();
		if (Floors.Num() > 0)
		{
			OverviewLocation = Builder->GetFloorCenter(Floors.Last()); // start on the top floor
		}
	}
	SetActorLocationAndRotation(OverviewLocation, FRotator::ZeroRotator); // the view yaw lives on the spring arm
	Distance = OverviewDistance;
	ApplyView();

	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->OnSensorSelected.AddDynamic(this, &AParkLinkCameraPawn::HandleSensorSelected);
	}
}

void AParkLinkCameraPawn::HandleSensorSelected(AParkLinkSensorBase* Sensor)
{
	if (bFlyToSelection && Sensor)
	{
		FlyToSensor(Sensor);
	}
}

void AParkLinkCameraPawn::FlyTo(FVector Location, float NewDistance, float Duration)
{
	FlyFromLocation = GetActorLocation();
	FlyToLocation = Location;
	FlyFromDistance = Distance;
	FlyToDistance = NewDistance > 0.f ? FMath::Clamp(NewDistance, MinDistance, MaxDistance) : Distance;
	FlyDuration = FMath::Max(0.01f, Duration);
	FlyAlpha = 0.f;
	bFlying = true;
}

void AParkLinkCameraPawn::FlyToSensor(AParkLinkSensorBase* Sensor, float Duration)
{
	if (Sensor)
	{
		FlyTo(Sensor->GetFocusLocation(), FMath::Min(Distance, FocusDistance), Duration);
	}
}

void AParkLinkCameraPawn::FlyToOverview(float Duration)
{
	FVector Target = OverviewLocation;
	if (AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this))
	{
		Target = Builder->GetFloorCenter(Builder->GetFocusedFloor());
	}
	FlyTo(Target, OverviewDistance, Duration);
}

void AParkLinkCameraPawn::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	HandleInput(DeltaSeconds);
	if (bAutoOrbit)
	{
		Yaw += AutoOrbitSpeed * DeltaSeconds;
	}

	if (bFlying)
	{
		FlyAlpha = FMath::Min(1.f, FlyAlpha + DeltaSeconds / FlyDuration);
		const float T = FMath::InterpEaseInOut(0.f, 1.f, FlyAlpha, 2.f);
		SetActorLocation(FMath::Lerp(FlyFromLocation, FlyToLocation, T));
		Distance = FMath::Lerp(FlyFromDistance, FlyToDistance, T);
		bFlying = FlyAlpha < 1.f;
	}
	ApplyView();
}

void AParkLinkCameraPawn::HandleInput(float DeltaSeconds)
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

	// Keyboard pan (relative to camera yaw).
	FVector2D Move = FVector2D::ZeroVector;
	if (PC->IsInputKeyDown(EKeys::W) || PC->IsInputKeyDown(EKeys::Up)) { Move.X += 1.f; }
	if (PC->IsInputKeyDown(EKeys::S) || PC->IsInputKeyDown(EKeys::Down)) { Move.X -= 1.f; }
	if (PC->IsInputKeyDown(EKeys::D) || PC->IsInputKeyDown(EKeys::Right)) { Move.Y += 1.f; }
	if (PC->IsInputKeyDown(EKeys::A) || PC->IsInputKeyDown(EKeys::Left)) { Move.Y -= 1.f; }

	const FRotator YawRot(0.f, Yaw, 0.f);
	const FVector Forward = YawRot.RotateVector(FVector::ForwardVector);
	const FVector Right = YawRot.RotateVector(FVector::RightVector);
	if (!Move.IsNearlyZero())
	{
		bFlying = false;
		const FVector Delta = (Forward * Move.X + Right * Move.Y).GetSafeNormal() * PanSpeed * Distance * DeltaSeconds;
		AddActorWorldOffset(Delta);
	}

	if (PC->IsInputKeyDown(EKeys::Q)) { Yaw -= RotateSpeed * DeltaSeconds; }
	if (PC->IsInputKeyDown(EKeys::E)) { Yaw += RotateSpeed * DeltaSeconds; }

	// Wheel zoom.
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		bFlying = false;
		Distance *= (1.f - ZoomStep);
	}
	if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		bFlying = false;
		Distance *= (1.f + ZoomStep);
	}
	Distance = FMath::Clamp(Distance, MinDistance, MaxDistance);

	// Mouse drag: right = rotate/tilt, middle = pan. Uses cursor position so it works with a visible cursor.
	FVector2D Mouse;
	const bool bHasMouse = PC->GetMousePosition(Mouse.X, Mouse.Y);
	if (bHasMouse && bHasLastMouse)
	{
		const FVector2D MouseDelta = Mouse - LastMousePosition;
		if (PC->IsInputKeyDown(EKeys::RightMouseButton))
		{
			Yaw += MouseDelta.X * MouseRotateSpeed;
			Pitch = FMath::Clamp(Pitch - MouseDelta.Y * MouseRotateSpeed, MinPitch, MaxPitch);
		}
		else if (PC->IsInputKeyDown(EKeys::MiddleMouseButton) && !MouseDelta.IsNearlyZero())
		{
			bFlying = false;
			const float UnitsPerPixel = Distance * 0.0012f;
			AddActorWorldOffset((-Right * MouseDelta.X + Forward * MouseDelta.Y) * UnitsPerPixel);
		}
	}
	LastMousePosition = Mouse;
	bHasLastMouse = bHasMouse;

	if (PC->WasInputKeyJustPressed(EKeys::F))
	{
		if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
		{
			FlyToSensor(Subsystem->GetSelectedSensor());
		}
	}
	if (PC->WasInputKeyJustPressed(EKeys::Home))
	{
		FlyToOverview();
	}
}

void AParkLinkCameraPawn::ApplyView()
{
	SpringArm->TargetArmLength = Distance;
	SpringArm->SetRelativeRotation(FRotator(Pitch, Yaw, 0.f));
}
