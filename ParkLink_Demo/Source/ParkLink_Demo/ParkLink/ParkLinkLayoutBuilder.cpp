// ParkLink - builds the multi-floor car park and controls floor visibility.

#include "ParkLinkLayoutBuilder.h"

#include "Components/BillboardComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ParkLinkDevices.h"
#include "ParkLinkFloorShell.h"
#include "ParkLinkLog.h"
#include "ParkLinkParkingBay.h"

namespace
{
	const TCHAR* FloorTagPrefix = TEXT("ParkLinkFloor_");

	/** Rectangle minus a hole (both XY, same Z range): up to 4 boxes. */
	TArray<FBox> SubtractHole(const FBox& Rect, const FBox& Hole)
	{
		TArray<FBox> Out;
		const FBox H(FVector(FMath::Max(Hole.Min.X, Rect.Min.X), FMath::Max(Hole.Min.Y, Rect.Min.Y), Rect.Min.Z),
			FVector(FMath::Min(Hole.Max.X, Rect.Max.X), FMath::Min(Hole.Max.Y, Rect.Max.Y), Rect.Max.Z));
		if (H.Min.X >= H.Max.X || H.Min.Y >= H.Max.Y)
		{
			Out.Add(Rect);
			return Out;
		}
		Out.Add(FBox(Rect.Min, FVector(Rect.Max.X, H.Min.Y, Rect.Max.Z)));                                // below (−Y)
		Out.Add(FBox(FVector(Rect.Min.X, H.Max.Y, Rect.Min.Z), Rect.Max));                                // above (+Y)
		Out.Add(FBox(FVector(Rect.Min.X, H.Min.Y, Rect.Min.Z), FVector(H.Min.X, H.Max.Y, Rect.Max.Z)));   // left
		Out.Add(FBox(FVector(H.Max.X, H.Min.Y, Rect.Min.Z), FVector(Rect.Max.X, H.Max.Y, Rect.Max.Z)));   // right
		Out.RemoveAll([](const FBox& B) { return B.Max.X - B.Min.X < 1.f || B.Max.Y - B.Min.Y < 1.f; });
		return Out;
	}
}

AParkLinkLayoutBuilder::AParkLinkLayoutBuilder()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SceneRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(SceneRoot);
#if WITH_EDITORONLY_DATA
	if (UBillboardComponent* Sprite = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("Sprite")))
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
	ShellClass = AParkLinkFloorShell::StaticClass();

	// Matches Tools/config.yaml. GF at street level, B1 one floor below.
	FParkLinkFloorLayout GF;
	GF.FloorId = TEXT("GF");
	GF.DisplayName = TEXT("Ground floor");
	GF.COSensors = 2;
	GF.bHasGates = true;

	FParkLinkFloorLayout B1;
	B1.FloorId = TEXT("B1");
	B1.DisplayName = TEXT("Basement 1");
	B1.Offset = FVector(0.f, 0.f, -FloorHeight);
	B1.COSensors = 4;

	Floors = { GF, B1 };
}

AParkLinkLayoutBuilder* AParkLinkLayoutBuilder::Find(const UObject* WorldContext)
{
	UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return nullptr;
	}
	TActorIterator<AParkLinkLayoutBuilder> It(World);
	return It ? *It : nullptr;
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

	const TArray<FString> Ids = GetFloorIdsBottomToTop();
	if (FocusedFloor.IsEmpty() && Ids.Num() > 0)
	{
		FocusedFloor = Ids.Last(); // start on the top floor
	}
	ApplyFloorVisibility();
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
	return FBox(FVector(-BayWidth * 0.5f, -BayDepth * 0.5f, 0.f),
		FVector((Columns - 0.5f) * BayWidth, GetRowY(Rows - 1) + BayDepth * 0.5f, CeilingHeight));
}

FBox AParkLinkLayoutBuilder::GetFloorSlabBox(const FParkLinkFloorLayout& Floor) const
{
	const FBox Bays = GetFloorBayBox(Floor);
	return FBox(FVector(Bays.Min.X - Margin, Bays.Min.Y - Margin, -SlabThickness), FVector(Bays.Max.X + Margin, Bays.Max.Y + Margin, 0.f));
}

FBox AParkLinkLayoutBuilder::GetRampBox(const FParkLinkFloorLayout& Floor) const
{
	const FBox Slab = GetFloorSlabBox(Floor);
	const FBox Bays = GetFloorBayBox(Floor);
	const float MaxY = Slab.Max.Y - WallThickness - 20.f;
	const float MinX = Bays.Min.X + 200.f;
	return FBox(FVector(MinX, MaxY - RampWidth, -SlabThickness), FVector(MinX + RampLength, MaxY, 0.f));
}

FBox AParkLinkLayoutBuilder::GetLayoutBounds() const
{
	FBox Bounds(ForceInit);
	for (const FParkLinkFloorLayout& Floor : Floors)
	{
		Bounds += GetFloorSlabBox(Floor).ShiftBy(Floor.Offset);
		Bounds += Floor.Offset + FVector(0.f, 0.f, FloorHeight);
	}
	return Bounds.IsValid ? Bounds.TransformBy(GetActorTransform()) : FBox(GetActorLocation(), GetActorLocation());
}

const FParkLinkFloorLayout* AParkLinkLayoutBuilder::FindFloor(const FString& FloorId) const
{
	return Floors.FindByPredicate([&FloorId](const FParkLinkFloorLayout& F) { return F.FloorId == FloorId; });
}

TArray<const FParkLinkFloorLayout*> AParkLinkLayoutBuilder::GetFloorsBottomToTop() const
{
	TArray<const FParkLinkFloorLayout*> Out;
	for (const FParkLinkFloorLayout& Floor : Floors)
	{
		Out.Add(&Floor);
	}
	Out.StableSort([](const FParkLinkFloorLayout& A, const FParkLinkFloorLayout& B) { return A.Offset.Z < B.Offset.Z; });
	return Out;
}

// ------------------------------------------------------------------------- build

void AParkLinkLayoutBuilder::BuildLayout()
{
	if (!GetWorld())
	{
		return;
	}
	ClearLayout();
#if WITH_EDITOR
	Modify();
#endif
	const TArray<const FParkLinkFloorLayout*> Sorted = GetFloorsBottomToTop();
	for (int32 Index = 0; Index < Sorted.Num(); ++Index)
	{
		const FParkLinkFloorLayout* Below = Index > 0 ? Sorted[Index - 1] : nullptr;
		const FParkLinkFloorLayout* Above = Index + 1 < Sorted.Num() ? Sorted[Index + 1] : nullptr;
		if (bBuildShell)
		{
			BuildShell(*Sorted[Index], Above, Below);
		}
		BuildFloor(*Sorted[Index]);
	}
	UE_LOG(LogParkLink, Log, TEXT("Layout builder: spawned %d actors for %d floors"), GeneratedActors.Num(), Floors.Num());
	ApplyFloorVisibility();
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

void AParkLinkLayoutBuilder::BuildShell(const FParkLinkFloorLayout& Floor, const FParkLinkFloorLayout* FloorAbove, const FParkLinkFloorLayout* FloorBelow)
{
	UWorld* World = GetWorld();
	if (!World || !*ShellClass)
	{
		return;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FTransform Transform = FTransform(Floor.Offset) * GetActorTransform();
	AParkLinkFloorShell* Shell = World->SpawnActor<AParkLinkFloorShell>(ShellClass, Transform, Params);
	if (!Shell)
	{
		return;
	}
	Shell->FloorId = Floor.FloorId;
	Shell->ResetShell();

	const FBox Slab = GetFloorSlabBox(Floor);
	const FBox Bays = GetFloorBayBox(Floor);
	const float WallTop = FloorHeight - SlabThickness;
	const int32 Rows = GetRowCount(Floor);
	const int32 Aisles = FMath::Max(1, FMath::DivideAndRoundUp(Rows, 2));

	// --- Slab, with a hole where the ramp goes down to the floor below.
	TArray<FBox> SlabPieces;
	if (FloorBelow)
	{
		const FBox Hole = GetRampBox(Floor);
		SlabPieces = SubtractHole(Slab, Hole);

		// Railings around the hole (the open end at Hole.Min.X is where you walk onto the ramp).
		const float RailH = 110.f, RailT = 15.f;
		Shell->AddBox(EParkLinkShellPart::Railing, FBox(FVector(Hole.Min.X, Hole.Min.Y - RailT, 0.f), FVector(Hole.Max.X, Hole.Min.Y, RailH)));
		Shell->AddBox(EParkLinkShellPart::Railing, FBox(FVector(Hole.Max.X, Hole.Min.Y - RailT, 0.f), FVector(Hole.Max.X + RailT, Hole.Max.Y, RailH)));
	}
	else
	{
		SlabPieces.Add(Slab);
	}
	for (const FBox& Piece : SlabPieces)
	{
		Shell->AddBox(EParkLinkShellPart::Floor, Piece);
	}

	// --- Ramp coming down from the floor above lands on this floor.
	if (FloorAbove)
	{
		const FVector Rel = FloorAbove->Offset - Floor.Offset;
		const FBox Ramp = GetRampBox(*FloorAbove).ShiftBy(FVector(Rel.X, Rel.Y, 0.f));
		const float CenterY = Ramp.GetCenter().Y;
		Shell->AddRamp(FVector(Ramp.Min.X, CenterY, Rel.Z), FVector(Ramp.Max.X, CenterY, 0.f), Ramp.Max.Y - Ramp.Min.Y, SlabThickness);
		// Low wall under the high end of the ramp so nobody walks into its underside.
		Shell->AddBox(EParkLinkShellPart::Railing, FBox(FVector(Ramp.Min.X, Ramp.Min.Y - 15.f, 0.f), FVector(Ramp.Min.X + (Ramp.Max.X - Ramp.Min.X) * 0.6f, Ramp.Min.Y, 110.f)));
	}

	// --- Street in front of the entrance.
	const float LaneY = GetAisleY(0);
	const float GapHalf = AisleWidth * 0.5f + 300.f;
	if (Floor.bHasGates)
	{
		Shell->AddBox(EParkLinkShellPart::Floor, FBox(FVector(Slab.Min.X - 2500.f, LaneY - GapHalf, -SlabThickness), FVector(Slab.Min.X, LaneY + GapHalf, 0.f)));
	}

	// --- Perimeter walls (entrance gap on the -X side for the gate floor).
	// Each wall is added twice: full height (walk mode) and as a low parapet (orbit view).
	const float T = WallThickness;
	auto AddWall = [Shell, WallTop](const FVector& Min, const FVector& Max)
	{
		Shell->AddBox(EParkLinkShellPart::Wall, FBox(Min, FVector(Max.X, Max.Y, WallTop)));
		Shell->AddBox(EParkLinkShellPart::WallLow, FBox(Min, FVector(Max.X, Max.Y, 110.f)));
	};
	AddWall(FVector(Slab.Min.X, Slab.Min.Y, 0.f), FVector(Slab.Max.X, Slab.Min.Y + T, 0.f));
	AddWall(FVector(Slab.Min.X, Slab.Max.Y - T, 0.f), FVector(Slab.Max.X, Slab.Max.Y, 0.f));
	AddWall(FVector(Slab.Max.X - T, Slab.Min.Y, 0.f), FVector(Slab.Max.X, Slab.Max.Y, 0.f));
	if (Floor.bHasGates)
	{
		AddWall(FVector(Slab.Min.X, Slab.Min.Y, 0.f), FVector(Slab.Min.X + T, LaneY - GapHalf, 0.f));
		AddWall(FVector(Slab.Min.X, LaneY + GapHalf, 0.f), FVector(Slab.Min.X + T, Slab.Max.Y, 0.f));
		// Lintel above the entrance opening (full walls only).
		Shell->AddBox(EParkLinkShellPart::Wall, FBox(FVector(Slab.Min.X, LaneY - GapHalf, WallTop - 120.f), FVector(Slab.Min.X + T, LaneY + GapHalf, WallTop)));
	}
	else
	{
		AddWall(FVector(Slab.Min.X, Slab.Min.Y, 0.f), FVector(Slab.Min.X + T, Slab.Max.Y, 0.f));
	}

	// --- Columns on the back lines of the bay rows, every N bays.
	TArray<float> BackLines;
	BackLines.Add(-BayDepth * 0.5f);
	for (int32 Row = 1; Row + 1 < Rows; Row += 2)
	{
		BackLines.Add(GetRowY(Row) + BayDepth * 0.5f); // between back-to-back rows
	}
	if (Rows > 1)
	{
		BackLines.Add(GetRowY(Rows - 1) + BayDepth * 0.5f);
	}
	const int32 Columns = FMath::Min(Floor.BaysPerRow, Floor.BayCount);
	const float ColumnHalf = 30.f;
	for (const float Y : BackLines)
	{
		for (int32 Bay = 0; Bay <= Columns; Bay += FMath::Max(1, ColumnEveryNBays))
		{
			const float X = Bay * BayWidth - BayWidth * 0.5f;
			Shell->AddBox(EParkLinkShellPart::Column, FBox(FVector(X - ColumnHalf, Y - ColumnHalf, 0.f), FVector(X + ColumnHalf, Y + ColumnHalf, WallTop)));
			// Yellow / black hazard bands at the bottom of each column.
			const float BandHalf = ColumnHalf + 2.f;
			for (int32 Band = 0; Band < 4; ++Band)
			{
				Shell->AddBox(Band % 2 ? EParkLinkShellPart::HazardBlack : EParkLinkShellPart::HazardYellow,
					FBox(FVector(X - BandHalf, Y - BandHalf, Band * 25.f), FVector(X + BandHalf, Y + BandHalf, (Band + 1) * 25.f)));
			}
		}
	}

	// --- Painted markings (flat boxes just above the slab; bay status tint sits below them).
	auto Paint = [Shell](EParkLinkShellPart Part, float X0, float Y0, float X1, float Y1)
	{
		Shell->AddBox(Part, FBox(FVector(FMath::Min(X0, X1), FMath::Min(Y0, Y1), 0.f), FVector(FMath::Max(X0, X1), FMath::Max(Y0, Y1), 1.2f)));
	};
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const int32 InRow = FMath::Min(Floor.BaysPerRow, Floor.BayCount - Row * Floor.BaysPerRow);
		const float RowY = GetRowY(Row);
		// White separator lines between bays.
		for (int32 Bay = 0; Bay <= InRow; ++Bay)
		{
			const float X = Bay * BayWidth - BayWidth * 0.5f;
			Paint(EParkLinkShellPart::PaintWhite, X - 8.f, RowY - BayDepth * 0.5f + 10.f, X + 8.f, RowY + BayDepth * 0.5f - 10.f);
		}
		// Wheel stops at the back (wall side) of each bay: -Y for even rows, +Y for odd rows.
		const float StopY = (Row % 2) ? RowY + BayDepth * 0.5f - 55.f : RowY - BayDepth * 0.5f + 55.f;
		for (int32 Bay = 0; Bay < InRow; ++Bay)
		{
			const float X = Bay * BayWidth;
			Shell->AddBox(EParkLinkShellPart::Curb, FBox(FVector(X - 75.f, StopY - 9.f, 0.f), FVector(X + 75.f, StopY + 9.f, 12.f)));
		}
	}
	// One-way direction arrows (double chevrons) down the middle of each aisle.
	const float CosA = FMath::Cos(FMath::DegreesToRadians(40.f));
	const float SinA = FMath::Sin(FMath::DegreesToRadians(40.f));
	for (int32 Aisle = 0; Aisle < Aisles; ++Aisle)
	{
		const float Dir = (Aisle % 2 == 0) ? 1.f : -1.f;
		const float AisleY = GetAisleY(Aisle);
		for (float X = Bays.Min.X + 650.f; X < Bays.Max.X - 400.f; X += 1300.f)
		{
			for (int32 Chevron = 0; Chevron < 2; ++Chevron)
			{
				const FVector Tip(X - Dir * Chevron * 70.f, AisleY, 0.6f);
				for (const float Side : { -1.f, 1.f })
				{
					const FVector2D D(-Dir * CosA, Side * SinA);
					const FVector Center = Tip + FVector(D.X, D.Y, 0.f) * 95.f;
					Shell->AddRotatedBox(EParkLinkShellPart::PaintWhite, Center, FVector(190.f, 28.f, 1.2f), FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
				}
			}
		}
	}
	// Entrance: zebra crossing inside the opening + yellow divider between the IN and OUT lanes.
	if (Floor.bHasGates)
	{
		const float LaneYC = GetAisleY(0);
		const float Gap = AisleWidth * 0.5f + 300.f;
		for (float Y = LaneYC - Gap + 60.f; Y + 50.f < LaneYC + Gap - 40.f; Y += 100.f)
		{
			Paint(EParkLinkShellPart::PaintWhite, Slab.Min.X + WallThickness + 60.f, Y, Slab.Min.X + WallThickness + 260.f, Y + 50.f);
		}
		Paint(EParkLinkShellPart::PaintYellow, Slab.Min.X - 2450.f, LaneYC - 8.f, Slab.Min.X + WallThickness + 40.f, LaneYC + 8.f);
		Paint(EParkLinkShellPart::PaintYellow, Slab.Min.X + WallThickness + 300.f, LaneYC - 8.f, Bays.Min.X - 150.f, LaneYC + 8.f);
	}
	// Hatched yellow / black strip where the ramp starts going down.
	if (FloorBelow)
	{
		const FBox Hole = GetRampBox(Floor);
		int32 Stripe = 0;
		for (float Y = Hole.Min.Y; Y < Hole.Max.Y - 1.f; Y += 60.f, ++Stripe)
		{
			Paint(Stripe % 2 ? EParkLinkShellPart::HazardBlack : EParkLinkShellPart::HazardYellow, Hole.Min.X - 80.f, Y, Hole.Min.X, FMath::Min(Y + 60.f, Hole.Max.Y));
		}
	}

	// --- Ceiling lights along the aisles, then entrance and ramp.
	const float LightZ = WallTop - 6.f;
	const float RowLength = Bays.Max.X - Bays.Min.X;
	const int32 LightsPerAisle = FMath::Max(2, FMath::RoundToInt(RowLength / 700.f));
	for (int32 Aisle = 0; Aisle < Aisles; ++Aisle)
	{
		for (int32 Index = 0; Index < LightsPerAisle; ++Index)
		{
			const float X = Bays.Min.X + RowLength * (Index + 0.5f) / LightsPerAisle;
			Shell->AddCeilingLight(FVector(X, GetAisleY(Aisle), LightZ));
		}
	}
	Shell->AddCeilingLight(FVector(Slab.Min.X + Margin * 0.5f, LaneY, LightZ));
	if (FloorBelow || FloorAbove)
	{
		const FBox Ramp = GetRampBox(Floor);
		Shell->AddCeilingLight(FVector(Ramp.GetCenter().X, Ramp.GetCenter().Y - RampWidth, LightZ));
	}

	// --- Roof on the top floor (hidden in the orbit view).
	if (!FloorAbove)
	{
		Shell->AddBox(EParkLinkShellPart::Roof, FBox(FVector(Slab.Min.X, Slab.Min.Y, WallTop), FVector(Slab.Max.X, Slab.Max.Y, FloorHeight)));
	}

	// --- Big floor name painted on the floor near the entrance side.
	Shell->SetFloorLabel(Floor.FloorId, FVector(Slab.Min.X + Margin * 0.5f, LaneY + AisleWidth + 400.f, 2.f), FRotator(90.f, 180.f, 0.f));

	Track(Shell, Floor.FloorId, TEXT(""), FString::Printf(TEXT("%s-Shell"), *Floor.FloorId));
}

void AParkLinkLayoutBuilder::BuildFloor(const FParkLinkFloorLayout& Floor)
{
	const FString& Id = Floor.FloorId;
	const int32 Rows = GetRowCount(Floor);
	const int32 Aisles = FMath::Max(1, FMath::DivideAndRoundUp(Rows, 2));
	const FBox BayBox = GetFloorBayBox(Floor);
	const float RowLength = BayBox.Max.X - BayBox.Min.X;

	// Bays: odd rows face the other way so cars always enter from the aisle.
	for (int32 Index = 0; Index < Floor.BayCount; ++Index)
	{
		const int32 Row = Index / FMath::Max(1, Floor.BaysPerRow);
		const int32 Column = Index % FMath::Max(1, Floor.BaysPerRow);
		const FString DeviceId = FString::Printf(TEXT("%s-BAY-%03d"), *Id, Floor.FirstBayNumber + Index);
		const FVector Pos(Column * BayWidth, GetRowY(Row), 0.f);
		SpawnDevice(BayClass, DeviceId, Id, TEXT("Bays"), Floor.Offset + Pos, (Row % 2) ? 180.f : 0.f, [this](AParkLinkSensorBase* Sensor)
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
		const FVector Pos(BayBox.Min.X + RowLength * (Slot + 0.5f) / PerAisle + 150.f, GetAisleY(Aisle), CeilingHeight);
		SpawnDevice(COSensorClass, FString::Printf(TEXT("%s-CO-%03d"), *Id, Index + 1), Id, TEXT("Sensors"), Floor.Offset + Pos, 0.f);
	}

	// Cameras in the corners, looking at the middle of the floor.
	const FVector Center = BayBox.GetCenter();
	const float Inset = 250.f;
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
		SpawnDevice(CCTVClass, FString::Printf(TEXT("%s-CAM-%03d"), *Id, Index + 1), Id, TEXT("Cameras"), Floor.Offset + Pos, Yaw);
	}

	// Panic buttons on the far side of the floor, at the aisle ends.
	for (int32 Index = 0; Index < Floor.PanicButtons; ++Index)
	{
		const FVector Pos(BayBox.Max.X + Margin * 0.5f, GetAisleY(Index % Aisles) + (Index / Aisles) * 300.f, 0.f);
		SpawnDevice(PanicButtonClass, FString::Printf(TEXT("%s-PANIC-%03d"), *Id, Index + 1), Id, TEXT("Sensors"), Floor.Offset + Pos, 90.f);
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
		SpawnDevice(GateClass, FString::Printf(TEXT("%s-GATE-IN"), *Id), Id, TEXT("Entrance"), Floor.Offset + FVector(GateX, LaneY - LaneHalf, 0.f), 90.f, SetArm);
		SpawnDevice(GateClass, FString::Printf(TEXT("%s-GATE-OUT"), *Id), Id, TEXT("Entrance"), Floor.Offset + FVector(GateX, LaneY + LaneHalf, 0.f), -90.f, SetArm);
		SpawnDevice(LPRCameraClass, FString::Printf(TEXT("%s-LPR-IN"), *Id), Id, TEXT("Entrance"), Floor.Offset + FVector(GateX - 300.f, LaneY - LaneHalf - 60.f, 0.f), 90.f);
		SpawnDevice(LPRCameraClass, FString::Printf(TEXT("%s-LPR-OUT"), *Id), Id, TEXT("Entrance"), Floor.Offset + FVector(GateX + 300.f, LaneY + LaneHalf + 60.f, 0.f), -90.f);
	}
}

AActor* AParkLinkLayoutBuilder::SpawnDevice(TSubclassOf<AParkLinkSensorBase> Class, const FString& DeviceId, const FString& FloorId, const FString& SubFolder,
	const FVector& LocalPos, float Yaw, TFunction<void(AParkLinkSensorBase*)> Configure)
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
	Track(Sensor, FloorId, SubFolder, DeviceId);
	return Sensor;
}

void AParkLinkLayoutBuilder::Track(AActor* Actor, const FString& FloorId, const FString& SubFolder, const FString& Label)
{
	if (!Actor)
	{
		return;
	}
	if (USceneComponent* ActorRoot = Actor->GetRootComponent())
	{
		ActorRoot->SetMobility(EComponentMobility::Movable);
	}
	Actor->Tags.AddUnique(FloorTag(FloorId));
	Actor->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
#if WITH_EDITOR
	if (!GetWorld()->IsGameWorld())
	{
		const FString Folder = SubFolder.IsEmpty() ? FString::Printf(TEXT("ParkLink/%s"), *FloorId) : FString::Printf(TEXT("ParkLink/%s/%s"), *FloorId, *SubFolder);
		Actor->SetFolderPath(*Folder);
		Actor->SetActorLabel(Label);
	}
#endif
	GeneratedActors.Add(Actor);
}

// ------------------------------------------------------------------------ floors

FName AParkLinkLayoutBuilder::FloorTag(const FString& FloorId)
{
	return FName(*(FString(FloorTagPrefix) + FloorId));
}

FString AParkLinkLayoutBuilder::FloorOfActor(const AActor* Actor)
{
	if (const AParkLinkSensorBase* Sensor = Cast<AParkLinkSensorBase>(Actor))
	{
		FString Floor;
		if (Sensor->DeviceId.Split(TEXT("-"), &Floor, nullptr))
		{
			return Floor;
		}
	}
	for (const FName& Tag : Actor->Tags)
	{
		const FString Text = Tag.ToString();
		if (Text.StartsWith(FloorTagPrefix))
		{
			return Text.RightChop(FCString::Strlen(FloorTagPrefix));
		}
	}
	return FString();
}

TArray<FString> AParkLinkLayoutBuilder::GetFloorIdsBottomToTop() const
{
	TArray<FString> Out;
	for (const FParkLinkFloorLayout* Floor : GetFloorsBottomToTop())
	{
		Out.Add(Floor->FloorId);
	}
	return Out;
}

FString AParkLinkLayoutBuilder::GetFloorDisplayName(const FString& FloorId) const
{
	const FParkLinkFloorLayout* Floor = FindFloor(FloorId);
	return Floor && !Floor->DisplayName.IsEmpty() ? Floor->DisplayName : FloorId;
}

void AParkLinkLayoutBuilder::SetFocusedFloor(const FString& FloorId)
{
	if (FindFloor(FloorId))
	{
		FocusedFloor = FloorId;
		ApplyFloorVisibility();
	}
}

void AParkLinkLayoutBuilder::SetInteriorMode(bool bInterior)
{
	bInteriorMode = bInterior;
	ApplyFloorVisibility();
}

void AParkLinkLayoutBuilder::ApplyFloorVisibility()
{
	const UWorld* World = GetWorld();
	if (!World || !World->IsGameWorld())
	{
		return; // the editor always shows everything
	}
	const TArray<FString> Order = GetFloorIdsBottomToTop();
	const int32 FocusIndex = Order.Find(FocusedFloor);

	for (AActor* Actor : GeneratedActors)
	{
		if (!IsValid(Actor))
		{
			continue;
		}
		const int32 Index = Order.Find(FloorOfActor(Actor));
		const bool bVisible = bInteriorMode || FocusIndex == INDEX_NONE || Index == INDEX_NONE || Index <= FocusIndex;
		Actor->SetActorHiddenInGame(!bVisible);
		Actor->SetActorEnableCollision(bVisible);
		if (AParkLinkFloorShell* Shell = Cast<AParkLinkFloorShell>(Actor))
		{
			Shell->SetInteriorLook(bInteriorMode);
		}

	}
}

FVector AParkLinkLayoutBuilder::GetFloorCenter(const FString& FloorId) const
{
	const FParkLinkFloorLayout* Floor = FindFloor(FloorId);
	if (!Floor)
	{
		return GetActorLocation();
	}
	const FVector Center = GetFloorBayBox(*Floor).GetCenter();
	return GetActorTransform().TransformPosition(Floor->Offset + FVector(Center.X, Center.Y, 0.f));
}

FTransform AParkLinkLayoutBuilder::GetFloorSpawnPoint(const FString& FloorId) const
{
	const FParkLinkFloorLayout* Floor = FindFloor(FloorId);
	if (!Floor)
	{
		return GetActorTransform();
	}
	const FBox Bays = GetFloorBayBox(*Floor);
	const FVector Local = Floor->Offset + FVector(Bays.Min.X - Margin * 0.25f, GetAisleY(0), 100.f);
	return FTransform(FRotator::ZeroRotator, Local) * GetActorTransform();
}

FVector AParkLinkLayoutBuilder::GetNearestAislePoint(const FVector& WorldLocation) const
{
	const FParkLinkFloorLayout* Floor = FindFloor(GetFloorAtHeight(WorldLocation.Z));
	if (!Floor)
	{
		return WorldLocation;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(WorldLocation) - Floor->Offset;
	const FBox Bays = GetFloorBayBox(*Floor);
	const int32 Aisles = FMath::Max(1, FMath::DivideAndRoundUp(GetRowCount(*Floor), 2));
	float BestY = GetAisleY(0);
	for (int32 Aisle = 1; Aisle < Aisles; ++Aisle)
	{
		if (FMath::Abs(GetAisleY(Aisle) - Local.Y) < FMath::Abs(BestY - Local.Y))
		{
			BestY = GetAisleY(Aisle);
		}
	}
	const float X = FMath::Clamp(Local.X, Bays.Min.X, Bays.Max.X);
	return GetActorTransform().TransformPosition(Floor->Offset + FVector(X, BestY, 100.f));
}

FString AParkLinkLayoutBuilder::GetFloorAtHeight(float WorldZ) const
{
	FString Best;
	float BestZ = -BIG_NUMBER;
	for (const FParkLinkFloorLayout* Floor : GetFloorsBottomToTop())
	{
		const float FloorZ = GetActorTransform().TransformPosition(Floor->Offset).Z;
		if (FloorZ <= WorldZ + 50.f && FloorZ > BestZ)
		{
			BestZ = FloorZ;
			Best = Floor->FloorId;
		}
	}
	if (Best.IsEmpty())
	{
		const TArray<FString> Ids = GetFloorIdsBottomToTop();
		return Ids.Num() > 0 ? Ids[0] : FString();
	}
	return Best;
}

TArray<FVector> AParkLinkLayoutBuilder::GetRouteTo(const FVector& TargetWorld) const
{
	TArray<FVector> Route;
	const TArray<const FParkLinkFloorLayout*> Sorted = GetFloorsBottomToTop();
	const FParkLinkFloorLayout* Target = FindFloor(GetFloorAtHeight(TargetWorld.Z));
	if (!Target || Sorted.Num() == 0)
	{
		return Route;
	}
	// Entrance floor = the one with gates (else the top floor).
	const FParkLinkFloorLayout* const* GateIt = Sorted.FindByPredicate([](const FParkLinkFloorLayout* F) { return F->bHasGates; });
	const FParkLinkFloorLayout* Gate = GateIt ? *GateIt : Sorted.Last();

	const FTransform& Xf = GetActorTransform();
	const float Lift = 4.f;
	auto Add = [&Route, &Xf](const FParkLinkFloorLayout* Floor, float X, float Y, float Z = 4.f /* just above the paint */)
	{
		Route.Add(Xf.TransformPosition(Floor->Offset + FVector(X, Y, Z)));
	};
	auto NearestAisleY = [this](const FParkLinkFloorLayout* Floor, float LocalY)
	{
		const int32 Aisles = FMath::Max(1, FMath::DivideAndRoundUp(GetRowCount(*Floor), 2));
		float Best = GetAisleY(0);
		for (int32 Aisle = 1; Aisle < Aisles; ++Aisle)
		{
			if (FMath::Abs(GetAisleY(Aisle) - LocalY) < FMath::Abs(Best - LocalY))
			{
				Best = GetAisleY(Aisle);
			}
		}
		return Best;
	};

	const FVector TargetLocal = Xf.InverseTransformPosition(TargetWorld) - Target->Offset;
	const float TargetAisleY = NearestAisleY(Target, TargetLocal.Y);

	// Start just past the entry barrier, on the main aisle.
	const FBox GateBays = GetFloorBayBox(*Gate);
	const float LeftLane = GateBays.Min.X - 250.f;
	Add(Gate, GateBays.Min.X - Margin * 0.5f + 120.f, GetAisleY(0));

	// Walk down floor by floor through the ramps until we reach the target floor.
	const int32 GateIndex = Sorted.Find(Gate);
	const int32 TargetIndex = Sorted.Find(Target);
	const FParkLinkFloorLayout* Current = Gate;
	for (int32 Index = GateIndex; Index > TargetIndex && Index > 0; --Index)
	{
		const FParkLinkFloorLayout* Upper = Sorted[Index];
		const FParkLinkFloorLayout* Lower = Sorted[Index - 1];
		const FBox Ramp = GetRampBox(*Upper);
		const float RampY = Ramp.GetCenter().Y;
		const FBox LowerBays = GetFloorBayBox(*Lower);
		Add(Upper, LeftLane, RampY);
		Add(Upper, Ramp.Min.X, RampY);
		const float Drop = Upper->Offset.Z - Lower->Offset.Z;
		Add(Lower, Ramp.Max.X, RampY, Lift); // bottom of the ramp
		Add(Lower, LowerBays.Max.X + 250.f, RampY);
		Current = Lower;
		(void)Drop;
	}

	if (Current == Gate)
	{
		// Same floor as the entrance: side lane, then along the bay's aisle.
		if (!FMath::IsNearlyEqual(TargetAisleY, GetAisleY(0)))
		{
			Add(Gate, LeftLane, GetAisleY(0));
			Add(Gate, LeftLane, TargetAisleY);
		}
	}
	else
	{
		// Arrived from the ramp on the right-hand lane.
		const FBox Bays = GetFloorBayBox(*Current);
		Add(Current, Bays.Max.X + 250.f, TargetAisleY);
	}
	Add(Target, TargetLocal.X, TargetAisleY);
	Add(Target, TargetLocal.X, TargetLocal.Y);
	return Route;
}
