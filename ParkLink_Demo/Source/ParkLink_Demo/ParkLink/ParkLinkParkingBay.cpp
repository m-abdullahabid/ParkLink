// ParkLink - one parking bay.

#include "ParkLinkParkingBay.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AParkLinkParkingBay::AParkLinkParkingBay()
{
	UStaticMesh* Cube = LoadEngineMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Plane = LoadEngineMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));

	Marking = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marking"));
	Marking->SetupAttachment(Root);
	Marking->SetStaticMesh(Plane);
	Marking->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Marking->SetCastShadow(false);

	CarRoot = CreateDefaultSubobject<USceneComponent>(TEXT("CarRoot"));
	CarRoot->SetupAttachment(Root);

	CarBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarBody"));
	CarBody->SetupAttachment(CarRoot);
	CarBody->SetStaticMesh(Cube);
	CarBody->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	CarBody->SetRelativeScale3D(FVector(1.8f, 4.3f, 0.8f));
	CarBody->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	CarCabin = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarCabin"));
	CarCabin->SetupAttachment(CarRoot);
	CarCabin->SetStaticMesh(Cube);
	CarCabin->SetRelativeLocation(FVector(0.f, -30.f, 125.f));
	CarCabin->SetRelativeScale3D(FVector(1.6f, 2.2f, 0.55f));
	CarCabin->SetCollisionProfileName(TEXT("BlockAllDynamic"));

	CarStaticMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarStaticMesh"));
	CarStaticMesh->SetupAttachment(CarRoot);
	CarStaticMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CarStaticMesh->SetVisibility(false);

	CarExtraMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CarExtraMesh"));
	CarExtraMesh->SetupAttachment(CarStaticMesh);
	CarExtraMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CarExtraMesh->SetVisibility(false);
	for (int32 Index = 0; Index < 4; ++Index)
	{
		UStaticMeshComponent* Wheel = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("CarWheel%d"), Index));
		Wheel->SetupAttachment(CarStaticMesh);
		Wheel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Wheel->SetVisibility(false);
		CarWheels.Add(Wheel);
	}

	CarSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CarSkeletalMesh"));
	CarSkeletalMesh->SetupAttachment(CarRoot);
	CarSkeletalMesh->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	CarSkeletalMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	CarSkeletalMesh->bEnableUpdateRateOptimizations = true;
	CarSkeletalMesh->SetVisibility(false);

	// Epic template cars (copied into Content/ConceptCar and Content/Vehicles). Missing assets are skipped.
	// Wheel positions come from the template skeletons (Phys_Wheel_* bones).
	if (UStaticMesh* Concept = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/ConceptCar/Car/SM_AutomotiveTP_Car.SM_AutomotiveTP_Car")))
	{
		FParkLinkCarModel Model;
		Model.StaticMesh = Concept;
		Model.PaintParameter = TEXT("PaintColor");
		CarModels.Add(Model);
	}
	if (UStaticMesh* Sports = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SportsCar/SM_SportsCar.SM_SportsCar")))
	{
		FParkLinkCarModel Model;
		Model.StaticMesh = Sports;
		Model.ExtraMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Glass.SM_SportsCar_Glass"));
		Model.WheelMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Vehicles/SportsCar/SM_SportsCar_Wheel.SM_SportsCar_Wheel"));
		Model.WheelPositions = { FVector(135.f, 90.f, 25.f), FVector(135.f, -90.f, 25.f), FVector(-129.2f, 90.f, 26.5f), FVector(-129.2f, -90.f, 26.5f) };
		Model.Offset = FVector(0.f, 0.f, 14.f); // wheel radius 39 cm, axle at 25 cm
		Model.PaintParameter = TEXT("Paint Tint");
		CarModels.Add(Model);
	}

	PlateLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PlateLabel"));
	PlateLabel->SetupAttachment(CarRoot);
	PlateLabel->SetRelativeLocation(FVector(0.f, 0.f, 210.f));
	PlateLabel->SetHorizontalAlignment(EHTA_Center);
	PlateLabel->SetVerticalAlignment(EVRTA_TextBottom);
	PlateLabel->SetWorldSize(45.f);
	PlateLabel->SetTextRenderColor(FColor(255, 230, 120));
	PlateLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateLabel->SetCastShadow(false);
	PlateLabel->SetUsingAbsoluteRotation(true);

	// Bays have many instances: keep the light small and cheap.
	StatusLightIntensity = 800.f;
	StatusLight->SetIntensity(StatusLightIntensity);
	StatusLight->SetAttenuationRadius(250.f);
	OkColor = FreeColor;
	bShowAlarmPulse = false; // overstays are quiet: amber lamp only
	LabelWorldSize = 30.f;
	LabelMaxScale = 2.5f; // 120 bay numbers: keep them small from far away

	CarColors = {
		FLinearColor(0.85f, 0.85f, 0.88f), // white
		FLinearColor(0.05f, 0.05f, 0.06f), // black
		FLinearColor(0.45f, 0.47f, 0.5f),  // silver
		FLinearColor(0.1f, 0.2f, 0.55f),   // blue
		FLinearColor(0.55f, 0.08f, 0.08f), // maroon
		FLinearColor(0.15f, 0.3f, 0.2f),   // green
	};

	LayoutComponents();
}

void AParkLinkParkingBay::LayoutComponents()
{
	// Engine plane is 100x100 cm.
	Marking->SetRelativeScale3D(FVector(BaySize.X / 100.f, BaySize.Y / 100.f * 0.94f, 1.f)); // full width: white lines sit on top
	Marking->SetRelativeLocation(FVector(0.f, 0.f, 0.4f)); // under the painted lines (0..1.2 cm)

	// Lamp on a short post at the back (wall side) of the bay, label above it.
	const float BackY = -BaySize.Y * 0.5f + 25.f;
	StatusLamp->SetRelativeLocation(FVector(0.f, BackY, 40.f));
	// Bay number above the lamp post.
	Label->SetRelativeLocation(FVector(0.f, BackY, 70.f));
	Label->SetVerticalAlignment(EVRTA_TextBottom);
}

void AParkLinkParkingBay::OnConstruction(const FTransform& Transform)
{
	LayoutComponents();
	Super::OnConstruction(Transform);
}

FString AParkLinkParkingBay::GetLabelText() const
{
	// "B1-BAY-045" -> "045"
	FString Left, Number;
	return DeviceId.Split(TEXT("-"), &Left, &Number, ESearchCase::IgnoreCase, ESearchDir::FromEnd) ? Number : DeviceId;
}

FLinearColor AParkLinkParkingBay::GetStatusColor() const
{
	if (IsInAlarm())
	{
		return OverstayColor;
	}
	if (!bHasState)
	{
		return UnknownColor;
	}
	return CurrentState.IsOccupied() ? OccupiedColor : FreeColor;
}

void AParkLinkParkingBay::RefreshVisuals()
{
	Super::RefreshVisuals();

	const FLinearColor Status = GetStatusColor();
	SetMeshColor(Marking, Status * 0.45f);
	if (bHighlighted)
	{
		SetStatusColor(FLinearColor(0.1f, 0.6f, 1.0f), true);
		SetMeshColor(Marking, FLinearColor(0.1f, 0.6f, 1.0f));
	}

	// Car: drive in when occupied, out when free.
	const bool bOccupied = IsOccupied();
	if (bOccupied && ShownPlate != CurrentState.Plate)
	{
		ShownPlate = CurrentState.Plate;
		ApplyCarModel(ShownPlate);
	}
	if (PlateLabel)
	{
		PlateLabel->SetText(FText::FromString(ShownPlate));
		PlateLabel->SetVisibility(bShowPlate && bOccupied);
	}

	CarTarget = bOccupied ? 1.f : 0.f;
	const UWorld* World = GetWorld();
	const bool bAnimate = CarAnimSeconds > 0.f && World && World->IsGameWorld() && HasActorBegunPlay();
	if (!bAnimate)
	{
		CarAlpha = CarTarget;
	}
	CarRoot->SetRelativeLocation(FVector(0.f, (1.f - CarAlpha) * BaySize.Y, 0.f));
	SetCarVisible(CarAlpha > 0.f || CarTarget > 0.f);
	UpdateTickEnabled();
}

bool AParkLinkParkingBay::NeedsTick() const
{
	return Super::NeedsTick() || !FMath::IsNearlyEqual(CarAlpha, CarTarget);
}

void AParkLinkParkingBay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!FMath::IsNearlyEqual(CarAlpha, CarTarget))
	{
		CarAlpha = FMath::FInterpConstantTo(CarAlpha, CarTarget, DeltaSeconds, 1.f / FMath::Max(0.05f, CarAnimSeconds));
		// Ease-out: fast in the aisle, slow into the bay.
		const float Eased = 1.f - FMath::Square(1.f - CarAlpha);
		CarRoot->SetRelativeLocation(FVector(0.f, (1.f - Eased) * BaySize.Y, 0.f));
		SetCarVisible(CarAlpha > 0.f);
	}
}

void AParkLinkParkingBay::ApplyCarModel(const FString& Plate)
{
	const uint32 Hash = GetTypeHash(Plate);
	const FLinearColor Paint = CarColors.Num() > 0 ? CarColors[(Hash / 7) % CarColors.Num()] : FLinearColor::White;

	ActiveModel = -1;
	if (bUseCarModels && CarModels.Num() > 0)
	{
		const int32 Index = Hash % CarModels.Num();
		const FParkLinkCarModel& Model = CarModels[Index];
		const FTransform Local(Model.Rotation, Model.Offset, FVector(Model.Scale));
		if (Model.StaticMesh)
		{
			CarStaticMesh->SetStaticMesh(Model.StaticMesh);
			CarStaticMesh->SetRelativeTransform(Local);
			PaintMesh(CarStaticMesh, Model.PaintParameter, Paint);
			CarExtraMesh->SetStaticMesh(Model.ExtraMesh);
			for (int32 Wheel = 0; Wheel < CarWheels.Num(); ++Wheel)
			{
				const bool bHasWheel = Model.WheelMesh && Model.WheelPositions.IsValidIndex(Wheel);
				CarWheels[Wheel]->SetStaticMesh(bHasWheel ? Model.WheelMesh.Get() : nullptr);
				if (bHasWheel)
				{
					const FVector& Pos = Model.WheelPositions[Wheel];
					CarWheels[Wheel]->SetRelativeLocationAndRotation(Pos, FRotator(0.f, Pos.Y < 0.f ? 180.f : 0.f, 0.f));
				}
			}
			ActiveModel = Index;
		}
		else if (Model.SkeletalMesh)
		{
			CarSkeletalMesh->SetSkeletalMeshAsset(Model.SkeletalMesh);
			CarSkeletalMesh->SetRelativeTransform(Local);
			CarSkeletalMesh->RefreshBoneTransforms(); // reference pose (no animation)
			PaintMesh(CarSkeletalMesh, Model.PaintParameter, Paint);
			ActiveModel = Index;
		}
	}
	if (ActiveModel < 0)
	{
		SetMeshColor(CarBody, Paint);
		SetMeshColor(CarCabin, Paint * 0.4f);
	}
}

void AParkLinkParkingBay::PaintMesh(UMeshComponent* Mesh, FName Parameter, const FLinearColor& Color)
{
	// Tint only the slots whose material has the paint parameter (the body); glass and tyres stay as they are.
	for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
	{
		UMaterialInterface* Material = Mesh->GetMaterial(Slot);
		if (UMaterialInstanceDynamic* Existing = Cast<UMaterialInstanceDynamic>(Material))
		{
			Existing->SetVectorParameterValue(Parameter, Color);
			continue;
		}
		FLinearColor Current;
		if (Material && Material->GetVectorParameterValue(FHashedMaterialParameterInfo(Parameter), Current))
		{
			UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Material, this);
			Dynamic->SetVectorParameterValue(Parameter, Color);
			Mesh->SetMaterial(Slot, Dynamic);
		}
	}
}

void AParkLinkParkingBay::SetCarVisible(bool bVisible)
{
	// Hidden components still block clicks, so toggle collision too.
	const bool bModel = ActiveModel >= 0 && CarModels.IsValidIndex(ActiveModel);
	const bool bStatic = bModel && CarModels[ActiveModel].StaticMesh != nullptr;
	const bool bSkeletal = bModel && !bStatic;
	auto Show = [](UPrimitiveComponent* Comp, bool bShow)
	{
		Comp->SetVisibility(bShow);
		Comp->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	};
	Show(CarBody, bVisible && !bModel);
	Show(CarCabin, bVisible && !bModel);
	Show(CarStaticMesh, bVisible && bStatic);
	CarExtraMesh->SetVisibility(bVisible && bStatic && CarExtraMesh->GetStaticMesh() != nullptr);
	for (UStaticMeshComponent* Wheel : CarWheels)
	{
		Wheel->SetVisibility(bVisible && bStatic && Wheel->GetStaticMesh() != nullptr);
	}
	Show(CarSkeletalMesh, bVisible && bSkeletal);
	PlateLabel->SetVisibility(bVisible && bLabelsVisible && IsOccupied() && (bShowPlate || bHovered || bSelected));
}

void AParkLinkParkingBay::SetLabelsVisible(bool bVisible)
{
	Super::SetLabelsVisible(bVisible);
	SetCarVisible(CarAlpha > 0.f || CarTarget > 0.f);
}

void AParkLinkParkingBay::OnHoverChanged_Implementation(bool bNowHovered)
{
	Super::OnHoverChanged_Implementation(bNowHovered);
	SetCarVisible(CarAlpha > 0.f || CarTarget > 0.f);
}

void AParkLinkParkingBay::SetHighlighted(bool bNewHighlighted)
{
	if (bHighlighted != bNewHighlighted)
	{
		bHighlighted = bNewHighlighted;
		RefreshVisuals();
	}
}

void AParkLinkParkingBay::FaceCamera(const FVector& CameraLocation, float MaxDistance, bool bOnShownFloor)
{
	Super::FaceCamera(CameraLocation, MaxDistance, bOnShownFloor);
	if (PlateLabel && PlateLabel->IsVisible())
	{
		OrientLabel(PlateLabel, CameraLocation, 45.f);
	}
}
