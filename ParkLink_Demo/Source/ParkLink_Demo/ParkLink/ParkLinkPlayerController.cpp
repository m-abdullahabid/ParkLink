// ParkLink - input glue: cursor + clicks, floor switching, orbit <-> walk mode.

#include "ParkLinkPlayerController.h"

#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "ParkLinkCameraPawn.h"
#include "ParkLinkLayoutBuilder.h"
#include "ParkLinkLog.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"
#include "ParkLinkWalker.h"

AParkLinkPlayerController::AParkLinkPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	DefaultMouseCursor = EMouseCursor::Default;
	DefaultClickTraceChannel = ECC_Visibility;
	WalkerClass = AParkLinkWalker::StaticClass();
}

void AParkLinkPlayerController::BeginPlay()
{
	Super::BeginPlay();
	ApplyOrbitInput();
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->OnAlarm.AddDynamic(this, &AParkLinkPlayerController::HandleAlarm);
		Subsystem->OnDeviceUpdated.AddDynamic(this, &AParkLinkPlayerController::HandleDeviceUpdated);
		bBoundEvents = true;
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ParkLinkTour")))
	{
		StartTour();
	}
}

void AParkLinkPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (AParkLinkCameraPawn* Orbit = Cast<AParkLinkCameraPawn>(InPawn))
	{
		OrbitPawn = Orbit;
	}
}

void AParkLinkPlayerController::ApplyOrbitInput()
{
	bShowMouseCursor = true;
	bEnableClickEvents = true;
	bEnableMouseOverEvents = true;
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(InputMode);
}

void AParkLinkPlayerController::ApplyWalkInput()
{
	bShowMouseCursor = false;
	bEnableClickEvents = false;
	bEnableMouseOverEvents = false;
	SetInputMode(FInputModeGameOnly());
}

FString AParkLinkPlayerController::GetCurrentFloor() const
{
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	if (!Builder)
	{
		return FString();
	}
	if (bWalkMode && Walker)
	{
		return Builder->GetFloorAtHeight(Walker->GetActorLocation().Z - Walker->GetSimpleCollisionHalfHeight());
	}
	return Builder->GetFocusedFloor();
}

void AParkLinkPlayerController::GoToFloor(const FString& FloorId)
{
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	if (!Builder || !Builder->GetFloorIdsBottomToTop().Contains(FloorId))
	{
		return;
	}
	if (bWalkMode && Walker)
	{
		const FTransform Spawn = Builder->GetFloorSpawnPoint(FloorId);
		Walker->TeleportTo(Spawn.GetLocation(), Spawn.Rotator());
		SetControlRotation(Spawn.Rotator());
		return;
	}
	Builder->SetFocusedFloor(FloorId);
	if (OrbitPawn)
	{
		OrbitPawn->FlyTo(Builder->GetFloorCenter(FloorId), -1.f, 0.8f);
	}
}

void AParkLinkPlayerController::StepFloor(int32 Delta)
{
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	if (!Builder)
	{
		return;
	}
	const TArray<FString> Order = Builder->GetFloorIdsBottomToTop();
	const int32 Current = Order.Find(GetCurrentFloor());
	const int32 Next = FMath::Clamp((Current == INDEX_NONE ? Order.Num() - 1 : Current) + Delta, 0, Order.Num() - 1);
	if (Order.IsValidIndex(Next))
	{
		GoToFloor(Order[Next]);
	}
}

void AParkLinkPlayerController::SetWalkMode(bool bWalk)
{
	if (bWalk == bWalkMode)
	{
		return;
	}
	UWorld* World = GetWorld();
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	if (!World || !OrbitPawn)
	{
		return;
	}

	if (bWalk)
	{
		// Start where the orbit camera is looking, on the shown floor.
		const FString Floor = Builder ? Builder->GetFocusedFloor() : FString();
		FTransform Spawn = Builder ? Builder->GetFloorSpawnPoint(Floor) : OrbitPawn->GetActorTransform();
		if (Builder)
		{
			// Stand in the aisle nearest to where the orbit camera is looking.
			Spawn.SetLocation(Builder->GetNearestAislePoint(OrbitPawn->GetActorLocation() + FVector(0.f, 0.f, 50.f)));
		}
		Spawn.SetRotation(FRotator(0.f, OrbitPawn->GetViewYaw(), 0.f).Quaternion());

		if (Builder)
		{
			Builder->SetInteriorMode(true); // all floors + roof, so it looks like a building from inside
		}
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		Walker = World->SpawnActor<AParkLinkWalker>(*WalkerClass ? *WalkerClass : AParkLinkWalker::StaticClass(), Spawn, SpawnParams);
		if (!Walker)
		{
			UE_LOG(LogParkLink, Warning, TEXT("Could not spawn the walker"));
			if (Builder)
			{
				Builder->SetInteriorMode(false);
			}
			return;
		}
		Possess(Walker);
		SetControlRotation(Spawn.Rotator());
		SetViewTarget(OrbitPawn);
		SetViewTargetWithBlend(Walker, ModeBlendSeconds, VTBlend_EaseInOut, 2.f);
		ApplyWalkInput();
		bWalkMode = true;
	}
	else
	{
		// Back to the orbit camera, looking at where we were standing.
		const FVector Here = Walker ? Walker->GetActorLocation() : OrbitPawn->GetActorLocation();
		if (Builder)
		{
			const FString Floor = Builder->GetFloorAtHeight(Here.Z - 100.f);
			Builder->SetInteriorMode(false);
			Builder->SetFocusedFloor(Floor);
			OrbitPawn->SetActorLocation(FVector(Here.X, Here.Y, Builder->GetFloorCenter(Floor).Z));
		}
		Possess(OrbitPawn);
		if (Walker)
		{
			SetViewTarget(Walker);
		}
		SetViewTargetWithBlend(OrbitPawn, ModeBlendSeconds, VTBlend_EaseInOut, 2.f);
		if (Walker)
		{
			Walker->SetLifeSpan(ModeBlendSeconds + 0.1f); // keep it alive for the blend
			Walker->SetActorHiddenInGame(true);
			Walker->SetActorEnableCollision(false);
			Walker = nullptr;
		}
		ApplyOrbitInput();
		bWalkMode = false;
	}
}

void AParkLinkPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::V))
	{
		ToggleWalkMode();
	}
	if (WasInputKeyJustPressed(EKeys::T))
	{
		bTourRunning ? StopTour() : StartTour();
	}
	TickTour(DeltaTime);

	// Floors: 1 = lowest, 2 = next, ...; PageUp / PageDown step.
	static const FKey NumberKeys[9] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	if (AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this))
	{
		const TArray<FString> Order = Builder->GetFloorIdsBottomToTop();
		for (int32 Index = 0; Index < Order.Num() && Index < 9; ++Index)
		{
			if (WasInputKeyJustPressed(NumberKeys[Index]))
			{
				GoToFloor(Order[Index]);
			}
		}
	}
	if (WasInputKeyJustPressed(EKeys::PageUp)) { StepFloor(+1); }
	if (WasInputKeyJustPressed(EKeys::PageDown)) { StepFloor(-1); }

	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}

	// Billboard labels: face the camera, grow with distance, limited range in walk mode.
	if (PlayerCameraManager)
	{
		const FVector CameraLocation = PlayerCameraManager->GetCameraLocation();
		const float MaxDistance = bWalkMode ? WalkLabelDistance : 0.f;
		// Orbit view: only label the floor being shown (lower floors are under its slab).
		const FString ShownFloor = bWalkMode ? FString() : GetCurrentFloor();
		for (AParkLinkSensorBase* Sensor : Subsystem->GetSensors())
		{
			Sensor->FaceCamera(CameraLocation, MaxDistance, ShownFloor.IsEmpty() || Sensor->GetFloorId() == ShownFloor);
		}
	}

	if (WasInputKeyJustPressed(EKeys::Escape))
	{
		Subsystem->SelectSensor(nullptr);
	}

	// Orbit mode: clicking empty space clears the selection.
	// Clicks on devices are handled by the device itself (AParkLinkSensorBase::NotifyActorOnClicked).
	if (!bWalkMode && WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		FHitResult Hit;
		GetHitResultUnderCursor(ECC_Visibility, false, Hit);
		if (Hit.bBlockingHit && !Cast<AParkLinkSensorBase>(Hit.GetActor()))
		{
			Subsystem->SelectSensor(nullptr);
		}
	}
}

// ------------------------------------------------------------------ alarm focus

void AParkLinkPlayerController::FocusSensor(AParkLinkSensorBase* Sensor)
{
	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	if (!Sensor || !Subsystem || bWalkMode)
	{
		return;
	}
	if (AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this))
	{
		if (Builder->GetFocusedFloor() != Sensor->GetFloorId())
		{
			Builder->SetFocusedFloor(Sensor->GetFloorId());
		}
	}
	if (OrbitPawn)
	{
		OrbitPawn->bAutoOrbit = false;
	}
	Subsystem->SelectSensor(nullptr); // re-select so the camera always flies, even if it was selected
	Subsystem->SelectSensor(Sensor);
}

void AParkLinkPlayerController::HandleAlarm(const FParkLinkAlarm& Alarm)
{
	if (!bAutoFocusAlarms || bWalkMode || Alarm.Reason == TEXT("overstay"))
	{
		return; // overstays are frequent and quiet: listed in the HUD only
	}
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		FocusSensor(Subsystem->FindSensor(Alarm.DeviceId));
	}
}

void AParkLinkPlayerController::HandleDeviceUpdated(const FParkLinkDeviceState& State)
{
	if (!bFollowNextParkedCar || State.Type != ParkLinkDeviceTypes::ParkingBay || !State.IsOccupied())
	{
		return;
	}
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		if (AParkLinkSensorBase* Bay = Subsystem->FindSensor(State.DeviceId))
		{
			bFollowNextParkedCar = false;
			FocusSensor(Bay);
		}
	}
}

// ------------------------------------------------------------------- demo tour

namespace ParkLinkTour
{
	struct FStep
	{
		float Time;
		const TCHAR* Caption;
	};

	// Keep in sync with Tools/record_demo.ps1 (simulator keys: c at 15, o at 53, r at 65, p at 94, r at 106).
	const FStep Steps[] = {
		{ 0.f,   TEXT("Live digital twin of a 2-floor mall car park: 120 bays, every sensor streaming live") },
		{ 14.f,  TEXT("A car arrives: the LPR camera reads its plate and the barrier opens") },
		{ 21.f,  TEXT("The car parks and its bay turns red the moment the sensor reports it") },
		{ 34.f,  TEXT("Free spaces per floor update in real time") },
		{ 42.f,  TEXT("Switch floors: Basement 1") },
		{ 52.f,  TEXT("CO level spikes: the alarm fires and the camera flies straight to the sensor") },
		{ 66.f,  TEXT("Walk inside the building: the same live data, first person") },
		{ 80.f,  TEXT("Down to Basement 1") },
		{ 92.f,  TEXT("Panic button pressed: instant alert and location") },
		{ 106.f, TEXT("Any hardware plugs in: sensors > MQTT > ParkLink bridge > Unreal") },
		{ 122.f, nullptr }, // end
	};
}

void AParkLinkPlayerController::StartTour()
{
	if (bWalkMode)
	{
		SetWalkMode(false);
	}
	bTourRunning = true;
	TourTime = 0.f;
	TourStep = 0;
	UE_LOG(LogParkLink, Log, TEXT("Demo tour started"));
}

void AParkLinkPlayerController::StopTour()
{
	bTourRunning = false;
	bFollowNextParkedCar = false;
	TourCaption.Reset();
	if (Walker)
	{
		Walker->bAutoWalk = false;
	}
	UE_LOG(LogParkLink, Log, TEXT("Demo tour stopped"));
}

void AParkLinkPlayerController::ShowFloorOverview(const FString& FloorId, bool bOrbit)
{
	if (UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this))
	{
		Subsystem->SelectSensor(nullptr);
	}
	if (AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this))
	{
		Builder->SetFocusedFloor(FloorId);
	}
	if (OrbitPawn)
	{
		OrbitPawn->FlyToOverview(1.5f);
		OrbitPawn->bAutoOrbit = bOrbit;
	}
}

void AParkLinkPlayerController::TickTour(float DeltaTime)
{
	if (!bTourRunning)
	{
		return;
	}
	TourTime += DeltaTime;
	while (TourStep < UE_ARRAY_COUNT(ParkLinkTour::Steps) && TourTime >= ParkLinkTour::Steps[TourStep].Time)
	{
		RunTourStep(TourStep);
		++TourStep;
		if (!bTourRunning)
		{
			return;
		}
	}
}

void AParkLinkPlayerController::RunTourStep(int32 Step)
{
	const ParkLinkTour::FStep& Info = ParkLinkTour::Steps[Step];
	if (!Info.Caption)
	{
		StopTour();
		if (OrbitPawn)
		{
			OrbitPawn->bAutoOrbit = true; // keep circling after the tour
		}
		return;
	}
	TourCaption = Info.Caption;
	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	const TArray<FString> Floors = Builder ? Builder->GetFloorIdsBottomToTop() : TArray<FString>();
	const FString Top = Floors.Num() > 0 ? Floors.Last() : FString();
	const FString Bottom = Floors.Num() > 0 ? Floors[0] : FString();

	switch (Step)
	{
	case 0: // overview of the ground floor, slowly circling
		if (OrbitPawn)
		{
			OrbitPawn->SetViewYaw(-20.f);
		}
		ShowFloorOverview(Top, true);
		break;
	case 1: // entrance: frame the IN plate camera + barrier
		if (Subsystem)
		{
			FocusSensor(Subsystem->FindSensor(Top + TEXT("-LPR-IN")));
		}
		break;
	case 2: // follow whichever car parks next
		bFollowNextParkedCar = true;
		break;
	case 3:
		bFollowNextParkedCar = false;
		ShowFloorOverview(Top, true);
		break;
	case 4:
		ShowFloorOverview(Bottom, true);
		break;
	case 5: // CO alarm arrives from the simulator; HandleAlarm flies the camera there
		if (OrbitPawn)
		{
			OrbitPawn->bAutoOrbit = false;
		}
		break;
	case 6: // walk mode from the entrance of the top floor
		if (Subsystem)
		{
			Subsystem->SelectSensor(nullptr);
		}
		if (Builder)
		{
			Builder->SetFocusedFloor(Top);
		}
		if (OrbitPawn)
		{
			OrbitPawn->bAutoOrbit = false;
		}
		SetWalkMode(true);
		GoToFloor(Top);
		if (Walker)
		{
			Walker->SetAutoWalk(true, GetControlRotation().Yaw);
		}
		break;
	case 7:
		GoToFloor(Bottom);
		if (Walker)
		{
			Walker->SetAutoWalk(true, GetControlRotation().Yaw);
		}
		break;
	case 8: // back to the orbit view; the panic alarm from the simulator flies the camera
		if (Walker)
		{
			Walker->SetAutoWalk(false, 0.f);
		}
		SetWalkMode(false);
		ShowFloorOverview(Top, false);
		break;
	case 9:
		ShowFloorOverview(Top, true);
		break;
	default:
		break;
	}
}
