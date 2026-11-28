// ParkLink - one parking bay.

#include "ParkLinkParkingBay.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"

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

	PlateLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PlateLabel"));
	PlateLabel->SetupAttachment(CarRoot);
	PlateLabel->SetRelativeLocation(FVector(0.f, 0.f, 210.f));
	PlateLabel->SetHorizontalAlignment(EHTA_Center);
	PlateLabel->SetVerticalAlignment(EVRTA_TextBottom);
	PlateLabel->SetWorldSize(45.f);
	PlateLabel->SetTextRenderColor(FColor(255, 230, 120));
	PlateLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlateLabel->SetCastShadow(false);

	// Bays have many instances: keep the light small and cheap.
	StatusLightIntensity = 800.f;
	StatusLight->SetIntensity(StatusLightIntensity);
	StatusLight->SetAttenuationRadius(250.f);
	OkColor = FreeColor;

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
	Marking->SetRelativeScale3D(FVector(BaySize.X / 100.f * 0.92f, BaySize.Y / 100.f * 0.96f, 1.f));
	Marking->SetRelativeLocation(FVector(0.f, 0.f, 1.f));

	// Lamp on a short post at the back (wall side) of the bay, label above it.
	const float BackY = -BaySize.Y * 0.5f + 25.f;
	StatusLamp->SetRelativeLocation(FVector(0.f, BackY, 40.f));
	Label->SetRelativeLocation(FVector(0.f, BackY, 75.f));
	Label->SetWorldSize(40.f);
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
	SetMeshColor(Marking, Status * 0.6f);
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
		const FLinearColor Paint = CarColors.Num() > 0 ? CarColors[GetTypeHash(ShownPlate) % CarColors.Num()] : FLinearColor::White;
		SetMeshColor(CarBody, Paint);
		SetMeshColor(CarCabin, Paint * 0.4f);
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

void AParkLinkParkingBay::SetCarVisible(bool bVisible)
{
	// Hidden components still block clicks, so toggle collision too.
	CarRoot->SetVisibility(bVisible, true);
	const ECollisionEnabled::Type Collision = bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision;
	CarBody->SetCollisionEnabled(Collision);
	CarCabin->SetCollisionEnabled(Collision);
	PlateLabel->SetVisibility(bVisible && bShowPlate && IsOccupied());
}

void AParkLinkParkingBay::SetHighlighted(bool bNewHighlighted)
{
	if (bHighlighted != bNewHighlighted)
	{
		bHighlighted = bNewHighlighted;
		RefreshVisuals();
	}
}
