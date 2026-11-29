// ParkLink - animated route on the floor (Find My Car).

#include "ParkLinkRouteLine.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AParkLinkRouteLine::AParkLinkRouteLine()
{
	PrimaryActorTick.bCanEverTick = true;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SceneRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(SceneRoot);

	Dashes = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Dashes"));
	Dashes->SetupAttachment(SceneRoot);
	Dashes->SetUsingAbsoluteLocation(true);
	Dashes->SetUsingAbsoluteRotation(true);
	Dashes->SetUsingAbsoluteScale(true);
	Dashes->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	Dashes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Dashes->SetCastShadow(false);
	Dashes->SetMobility(EComponentMobility::Movable);

	Marker = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Marker"));
	Marker->SetupAttachment(SceneRoot);
	Marker->SetUsingAbsoluteLocation(true);
	Marker->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cone.Cone")));
	Marker->SetRelativeRotation(FRotator(180.f, 0.f, 0.f)); // point down at the bay
	Marker->SetRelativeScale3D(FVector(0.9f, 0.9f, 1.2f));
	Marker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Marker->SetCastShadow(false);
	Marker->SetVisibility(false);
}

void AParkLinkRouteLine::BeginPlay()
{
	Super::BeginPlay();
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ParkLink/Materials/M_PL_Glow.M_PL_Glow"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Glow)
	{
		Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}
	if (Glow)
	{
		DashMaterial = UMaterialInstanceDynamic::Create(Glow, this);
		DashMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		DashMaterial->SetScalarParameterValue(TEXT("Intensity"), 6.f);
		Dashes->SetMaterial(0, DashMaterial);
		MarkerMaterial = UMaterialInstanceDynamic::Create(Glow, this);
		MarkerMaterial->SetVectorParameterValue(TEXT("Color"), Color);
		MarkerMaterial->SetScalarParameterValue(TEXT("Intensity"), 10.f);
		Marker->SetMaterial(0, MarkerMaterial);
	}
}

void AParkLinkRouteLine::SetRoute(const TArray<FVector>& WorldPoints)
{
	Points = WorldPoints;
	Cumulative.Reset();
	TotalLength = 0.f;
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		if (Index > 0)
		{
			TotalLength += FVector::Dist(Points[Index - 1], Points[Index]);
		}
		Cumulative.Add(TotalLength);
	}
	Marker->SetVisibility(Points.Num() >= 2);
	Layout();
}

void AParkLinkRouteLine::ClearRoute()
{
	Points.Reset();
	Cumulative.Reset();
	TotalLength = 0.f;
	Dashes->ClearInstances();
	Marker->SetVisibility(false);
}

void AParkLinkRouteLine::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasRoute())
	{
		return;
	}
	Time += DeltaSeconds;
	Phase = FMath::Fmod(Phase + FlowSpeed * DeltaSeconds, Spacing);
	Layout();
	Marker->SetWorldLocation(Points.Last() + FVector(0.f, 0.f, 230.f + 25.f * FMath::Sin(Time * 3.f)));
	Marker->SetWorldRotation(FRotator(180.f, Time * 90.f, 0.f));
}

void AParkLinkRouteLine::Layout()
{
	const int32 Count = TotalLength > 1.f ? FMath::FloorToInt((TotalLength - Phase) / Spacing) + 1 : 0;
	if (Dashes->GetInstanceCount() != Count)
	{
		Dashes->ClearInstances();
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Dashes->AddInstance(FTransform::Identity, true);
		}
	}
	int32 Segment = 1;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float Distance = Phase + Index * Spacing;
		while (Segment < Points.Num() - 1 && Cumulative[Segment] < Distance)
		{
			++Segment;
		}
		const FVector& A = Points[Segment - 1];
		const FVector& B = Points[Segment];
		const float SegLength = FMath::Max(1.f, Cumulative[Segment] - Cumulative[Segment - 1]);
		const float Alpha = FMath::Clamp((Distance - Cumulative[Segment - 1]) / SegLength, 0.f, 1.f);
		const FVector Pos = FMath::Lerp(A, B, Alpha);
		// Dashes fade in size near the destination so the line "lands" in the bay.
		const float EndFade = FMath::Clamp((TotalLength - Distance) / 150.f, 0.3f, 1.f);
		const FTransform Transform((B - A).Rotation(), Pos, FVector(0.5f * EndFade, 0.16f, 0.025f));
		Dashes->UpdateInstanceTransform(Index, Transform, true, false, true);
	}
	Dashes->UpdateBounds();
	Dashes->MarkRenderStateDirty();
}
