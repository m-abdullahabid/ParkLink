// ParkLink - places bays in rows and auto-assigns device IDs.

#include "ParkLinkLayoutBuilder.h"

#include "Components/BillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "ParkLinkDevices.h"
#include "ParkLinkLog.h"
#include "ParkLinkParkingBay.h"

AParkLinkLayoutBuilder::AParkLinkLayoutBuilder()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(SceneRoot);
#if WITH_EDITORONLY_DATA
	UBillboardComponent* Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite"));
	if (Sprite)
	{
		Sprite->SetupAttachment(SceneRoot);
	}
#endif

	BayClass = AParkLinkParkingBay::StaticClass();
	COSensorClass = AParkLinkCOSensor::StaticClass();
	CCTVClass = AParkLinkCCTV::StaticClass();
	PanicButtonClass = AParkLinkPanicButton::StaticClass();
	GateClass = AParkLinkBarrierGate::StaticClass();
	LPRCameraClass = AParkLinkLPRCamera::StaticClass();
	SlabMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark.MI_PrototypeGrid_TopDark"));

	// Matches Tools/config.yaml.
	FParkLinkFloorLayout GF;
	GF.FloorId = TEXT("GF");
	GF.COSensors = 2;
	GF.bHasGates = true;

	FParkLinkFloorLayout B1;
	B1.FloorId = TEXT("B1");
	B1.Offset = FVector(0.f, 6000.f, 0.f);
	B1.COSensors = 4;

	Floors = { GF, B1 };
}

void AParkLinkLayoutBuilder::BeginPlay()
{
	Super::BeginPlay();

	GeneratedActors.RemoveAll([](const TObjectPtr<AActor>& Actor) { return !IsValid(Actor); });
	if (bBuildOnBeginPlayIfEmpty && GeneratedActors.Num() == 0)
	{
		UE_LOG(LogParkLink, Log, TEXT("Layout builder: no layout built in the editor, building one at runtime"));
		BuildLayout();
	}
}

// ---------------------------------------------------------------------- geometry

int32 AParkLinkLayoutBuilder::GetRowCount(const FParkLinkFloorLayout& Floor) const
{
	return FMath::DivideAndRoundUp(FMath::Max(0, Floor.BayCount), FMath::Max(1, Floor.BaysPerRow));
}

float AParkLinkLayoutBuilder::GetRowY(int32 Row) const
{
	// Rows come in facing pairs around an aisle, then back to back:
	// row0 | aisle | row1 row2 | aisle | row3 ...
	return Row * BayDepth + ((Row + 1) / 2) * AisleWidth;
}

float AParkLinkLayoutBuilder::GetAisleY(int32 Aisle) const
{
	return GetRowY(Aisle * 2) + (BayDepth + AisleWidth) * 0.5f;
}

FBox AParkLinkLayoutBuilder::GetFloorBayBox(const FParkLinkFloorLayout& Floor) const
{
	const int32 Rows = FMath::Max(1, GetRowCount(Floor));
	const int32 Columns = FMath::Max(1, FMath::Min(Floor.BaysPerRow, Floor.BayCount));
	const FVector Min(-BayWidth * 0.5f, -BayDepth * 0.5f, 0.f);
	const FVector Max((Columns - 0.5f) * BayWidth, GetRowY(Rows - 1) + BayDepth * 0.5f, CeilingHeight);
	return FBox(Min, Max).ShiftBy(Floor.Offset);
}

FBox AParkLinkLayoutBuilder::GetLayoutBounds() const
{
	FBox Bounds(ForceInit);
	for (const FParkLinkFloorLayout& Floor : Floors)
	{
		Bounds += GetFloorBayBox(Floor).ExpandBy(FVector(Margin, Margin, 0.f));
	}
	return Bounds.IsValid ? Bounds.TransformBy(GetActorTransform()) : FBox(GetActorLocation(), GetActorLocation());
}

// ------------------------------------------------------------------------- build

void AParkLinkLayoutBuilder::BuildLayout()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	ClearLayout();
#if WITH_EDITOR
	Modify();
#endif
	for (const FParkLinkFloorLayout& Floor : Floors)
	{
		BuildFloor(Floor);
	}
	UE_LOG(LogParkLink, Log, TEXT("Layout builder: spawned %d actors for %d floors"), GeneratedActors.Num(), Floors.Num());
}

void AParkLinkLayoutBuilder::ClearLayout()
{
#if WITH_EDITOR
	Modify();
#endif
	for (AActor* Actor : GeneratedActors)
	{
		if (IsValid(Actor))
		{
			Actor->Destroy();
		}
	}
	GeneratedActors.Reset();
}

void AParkLinkLayoutBuilder::BuildFloor(const FParkLinkFloorLayout& Floor)
{
	const FString& Id = Floor.FloorId;
	const FString Folder = FString::Printf(TEXT("ParkLink/%s"), *Id);
	const int32 Rows = GetRowCount(Floor);
	const int32 Aisles = FMath::Max(1, FMath::DivideAndRoundUp(Rows, 2));
	const FBox BayBox = GetFloorBayBox(Floor).ShiftBy(-Floor.Offset); // floor-local
	const float RowLength = BayBox.Max.X - BayBox.Min.X;

	if (bSpawnFloorSlabs)
	{
		SpawnSlab(Floor, BayBox);
	}

	// Bays: odd rows face the other way so cars always enter from the aisle.
	for (int32 Index = 0; Index < Floor.BayCount; ++Index)
	{
		const int32 Row = Index / FMath::Max(1, Floor.BaysPerRow);
		const int32 Column = Index % FMath::Max(1, Floor.BaysPerRow);
		const FString DeviceId = FString::Printf(TEXT("%s-BAY-%03d"), *Id, Floor.FirstBayNumber + Index);
		const FVector Pos(Column * BayWidth, GetRowY(Row), 0.f);
		SpawnDevice(BayClass, DeviceId, Folder + TEXT("/Bays"), Floor.Offset + Pos, (Row % 2) ? 180.f : 0.f, [this](AParkLinkSensorBase* Sensor)
		{
			if (AParkLinkParkingBay* Bay = Cast<AParkLinkParkingBay>(Sensor))
			{
				Bay->BaySize = FVector2D(BayWidth, BayDepth);
			}
		});
	}

	// CO sensors on the ceiling, spread along the aisles.
	const int32 PerAisle = FMath::Max(1, FMath::DivideAndRoundUp(Floor.COSensors, Aisles));
	for (int32 Index = 0; Index < Floor.COSensors; ++Index)
	{
		const int32 Aisle = Index % Aisles;
		const int32 Slot = Index / Aisles;
		const FVector Pos(BayBox.Min.X + RowLength * (Slot + 0.5f) / PerAisle, GetAisleY(Aisle), CeilingHeight);
		SpawnDevice(COSensorClass, FString::Printf(TEXT("%s-CO-%03d"), *Id, Index + 1), Folder + TEXT("/Sensors"), Floor.Offset + Pos, 0.f);
	}

	// Cameras in the corners, looking at the middle of the floor.
	const FVector Center = BayBox.GetCenter();
	const float Inset = 150.f;
	const FVector Corners[4] = {
		FVector(BayBox.Min.X - Inset, BayBox.Min.Y - Inset, CeilingHeight),
		FVector(BayBox.Max.X + Inset, BayBox.Min.Y - Inset, CeilingHeight),
		FVector(BayBox.Max.X + Inset, BayBox.Max.Y + Inset, CeilingHeight),
		FVector(BayBox.Min.X - Inset, BayBox.Max.Y + Inset, CeilingHeight),
	};
	for (int32 Index = 0; Index < Floor.Cameras; ++Index)
	{
		FVector Pos = Corners[Index % 4];
		Pos.X += (Index / 4) * 600.f * (Index % 2 ? -1.f : 1.f);
		// Camera body looks along local +Y.
		const float Yaw = (FVector(Center.X, Center.Y, 0.f) - FVector(Pos.X, Pos.Y, 0.f)).Rotation().Yaw - 90.f;
		SpawnDevice(CCTVClass, FString::Printf(TEXT("%s-CAM-%03d"), *Id, Index + 1), Folder + TEXT("/Cameras"), Floor.Offset + Pos, Yaw);
	}

	// Panic buttons on the far side of the floor, at the aisle ends.
	for (int32 Index = 0; Index < Floor.PanicButtons; ++Index)
	{
		const FVector Pos(BayBox.Max.X + Margin * 0.4f, GetAisleY(Index % Aisles) + (Index / Aisles) * 300.f, 0.f);
		SpawnDevice(PanicButtonClass, FString::Printf(TEXT("%s-PANIC-%03d"), *Id, Index + 1), Folder + TEXT("/Sensors"), Floor.Offset + Pos, 90.f);
	}

	// Entrance on the near side of aisle 0: IN lane and OUT lane, each with barrier + LPR camera.
	if (Floor.bHasGates)
	{
		const float GateX = BayBox.Min.X - Margin * 0.5f;
		const float LaneY = GetAisleY(0);
		const float LaneHalf = AisleWidth * 0.5f;
		// Barrier arms extend along local +X; yaw 90 points them along +Y (across the lane).
		auto SetArm = [LaneHalf](AParkLinkSensorBase* Sensor)
		{
			if (AParkLinkBarrierGate* Gate = Cast<AParkLinkBarrierGate>(Sensor))
			{
				Gate->ArmLength = LaneHalf - 30.f;
			}
		};
		SpawnDevice(GateClass, FString::Printf(TEXT("%s-GATE-IN"), *Id), Folder + TEXT("/Entrance"), Floor.Offset + FVector(GateX, LaneY - LaneHalf, 0.f), 90.f, SetArm);
		SpawnDevice(GateClass, FString::Printf(TEXT("%s-GATE-OUT"), *Id), Folder + TEXT("/Entrance"), Floor.Offset + FVector(GateX, LaneY + LaneHalf, 0.f), -90.f, SetArm);
		SpawnDevice(LPRCameraClass, FString::Printf(TEXT("%s-LPR-IN"), *Id), Folder + TEXT("/Entrance"), Floor.Offset + FVector(GateX - 350.f, LaneY - LaneHalf - 60.f, 0.f), 90.f);
		SpawnDevice(LPRCameraClass, FString::Printf(TEXT("%s-LPR-OUT"), *Id), Folder + TEXT("/Entrance"), Floor.Offset + FVector(GateX + 350.f, LaneY + LaneHalf + 60.f, 0.f), -90.f);
	}
}

AActor* AParkLinkLayoutBuilder::SpawnDevice(TSubclassOf<AParkLinkSensorBase> Class, const FString& DeviceId, const FString& Folder, const FVector& LocalPos, float Yaw,
	TFunction<void(AParkLinkSensorBase*)> Configure)
{
	UWorld* World = GetWorld();
	if (!World || !*Class)
	{
		return nullptr;
	}
	const FTransform Transform = FTransform(FRotator(0.f, Yaw, 0.f), LocalPos) * GetActorTransform();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.bDeferConstruction = true; // set DeviceId before BeginPlay registers it
	AParkLinkSensorBase* Sensor = World->SpawnActor<AParkLinkSensorBase>(Class, Transform, Params);
	if (!Sensor)
	{
		return nullptr;
	}
	Sensor->DeviceId = DeviceId;
	if (Configure)
	{
		Configure(Sensor);
	}
	Sensor->FinishSpawning(Transform);
	Track(Sensor, Folder, DeviceId);
	return Sensor;
}

void AParkLinkLayoutBuilder::SpawnSlab(const FParkLinkFloorLayout& Floor, const FBox& LocalBox)
{
	UWorld* World = GetWorld();
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	if (!World || !Plane)
	{
		return;
	}
	const FBox Box = LocalBox.ExpandBy(FVector(Margin, Margin, 0.f));
	const FVector Center = Box.GetCenter();
	const FVector Size = Box.GetSize();
	const FTransform Transform = FTransform(FRotator::ZeroRotator, Floor.Offset + FVector(Center.X, Center.Y, 0.f), FVector(Size.X / 100.f, Size.Y / 100.f, 1.f)) * GetActorTransform();

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AStaticMeshActor* Slab = World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Transform, Params))
	{
		UStaticMeshComponent* Mesh = Slab->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Mesh->SetStaticMesh(Plane);
		if (SlabMaterial)
		{
			Mesh->SetMaterial(0, SlabMaterial);
		}
		Slab->SetActorScale3D(Transform.GetScale3D());
		Track(Slab, FString::Printf(TEXT("ParkLink/%s"), *Floor.FloorId), FString::Printf(TEXT("%s-Floor"), *Floor.FloorId));
	}

	// Big floor name next to the slab.
	const FVector LabelPos = Floor.Offset + FVector(Box.Min.X + 200.f, Center.Y, 10.f);
	if (ATextRenderActor* Text = World->SpawnActor<ATextRenderActor>(ATextRenderActor::StaticClass(), FTransform(FRotator(90.f, 180.f, 0.f), LabelPos) * GetActorTransform(), Params))
	{
		UTextRenderComponent* TextComp = Text->GetTextRender();
		TextComp->SetText(FText::FromString(Floor.FloorId));
		TextComp->SetWorldSize(500.f);
		TextComp->SetHorizontalAlignment(EHTA_Center);
		TextComp->SetVerticalAlignment(EVRTA_TextCenter);
		TextComp->SetTextRenderColor(FColor(255, 255, 255));
		Track(Text, FString::Printf(TEXT("ParkLink/%s"), *Floor.FloorId), FString::Printf(TEXT("%s-Label"), *Floor.FloorId));
	}
}

void AParkLinkLayoutBuilder::Track(AActor* Actor, const FString& Folder, const FString& Label)
{
	if (!Actor)
	{
		return;
	}
	if (USceneComponent* ActorRoot = Actor->GetRootComponent())
	{
		ActorRoot->SetMobility(EComponentMobility::Movable);
	}
	Actor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
#if WITH_EDITOR
	if (!GetWorld()->IsGameWorld())
	{
		Actor->SetFolderPath(*Folder);
		Actor->SetActorLabel(Label);
	}
#endif
	GeneratedActors.Add(Actor);
}
