// ParkLink - the concrete shell of one parking floor.

#include "ParkLinkFloorShell.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	/** ParkLink material (made by Scripts/create_parklink_materials.py), or a template fallback if it is missing. */
	UMaterialInterface* LoadMaterial(const TCHAR* Name, const TCHAR* FallbackPath)
	{
		const FString Path = FString::Printf(TEXT("/Game/ParkLink/Materials/%s.%s"), Name, Name);
		if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			return Material;
		}
		return FallbackPath ? LoadObject<UMaterialInterface>(nullptr, FallbackPath) : nullptr;
	}

	const TCHAR* GridDark = TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_TopDark.MI_PrototypeGrid_TopDark");
	const TCHAR* GridGray = TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray.MI_PrototypeGrid_Gray");
	const TCHAR* GridGray2 = TEXT("/Game/LevelPrototyping/Materials/MI_PrototypeGrid_Gray_02.MI_PrototypeGrid_Gray_02");
	const TCHAR* Basic = TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial");
}

AParkLinkFloorShell::AParkLinkFloorShell()
{
	PrimaryActorTick.bCanEverTick = false;

	USceneComponent* SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SceneRoot->SetMobility(EComponentMobility::Movable);
	SetRootComponent(SceneRoot);

	UMaterialInterface* Concrete = LoadMaterial(TEXT("MI_PL_Concrete"), GridGray);

	FloorMesh = MakePart(TEXT("FloorMesh"), LoadMaterial(TEXT("MI_PL_Asphalt"), GridDark), true);
	WallMesh = MakePart(TEXT("WallMesh"), Concrete, true);
	WallLowMesh = MakePart(TEXT("WallLowMesh"), Concrete, true);
	ColumnMesh = MakePart(TEXT("ColumnMesh"), LoadMaterial(TEXT("MI_PL_Concrete"), GridGray2), true);
	RailingMesh = MakePart(TEXT("RailingMesh"), LoadMaterial(TEXT("MI_PL_PaintYellow"), GridGray2), true);
	RoofMesh = MakePart(TEXT("RoofMesh"), LoadMaterial(TEXT("MI_PL_Ceiling"), GridGray), true);
	LightFixtureMesh = MakePart(TEXT("LightFixtureMesh"), nullptr, false);
	PaintWhiteMesh = MakePart(TEXT("PaintWhiteMesh"), LoadMaterial(TEXT("MI_PL_PaintWhite"), Basic), false);
	PaintYellowMesh = MakePart(TEXT("PaintYellowMesh"), LoadMaterial(TEXT("MI_PL_PaintYellow"), Basic), false);
	HazardYellowMesh = MakePart(TEXT("HazardYellowMesh"), LoadMaterial(TEXT("MI_PL_PaintYellow"), Basic), false);
	HazardBlackMesh = MakePart(TEXT("HazardBlackMesh"), LoadMaterial(TEXT("MI_PL_HazardBlack"), Basic), false);
	CurbMesh = MakePart(TEXT("CurbMesh"), LoadMaterial(TEXT("MI_PL_ConcreteDark"), GridGray2), false);
	for (UInstancedStaticMeshComponent* Flat : { LightFixtureMesh.Get(), PaintWhiteMesh.Get(), PaintYellowMesh.Get() })
	{
		Flat->SetCastShadow(false);
	}

	for (int32 Index = 0; Index < MaxLights; ++Index)
	{
		UPointLightComponent* Light = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Light%02d"), Index));
		Light->SetupAttachment(SceneRoot);
		Light->SetMobility(EComponentMobility::Movable);
		Light->SetIntensityUnits(ELightUnits::Lumens);
		Light->SetIntensity(LightIntensityLumens);
		Light->SetAttenuationRadius(LightRadius);
		Light->SetLightColor(LightColor);
		Light->SetCastShadows(false);
		Light->SetVisibility(false);
		Lights.Add(Light);
	}

	FloorLabel = CreateDefaultSubobject<UTextRenderComponent>(TEXT("FloorLabel"));
	FloorLabel->SetupAttachment(SceneRoot);
	FloorLabel->SetWorldSize(400.f);
	FloorLabel->SetHorizontalAlignment(EHTA_Center);
	FloorLabel->SetVerticalAlignment(EVRTA_TextCenter);
	FloorLabel->SetTextRenderColor(FColor(255, 210, 60));
	FloorLabel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	FloorLabel->SetCastShadow(false);
}

UInstancedStaticMeshComponent* AParkLinkFloorShell::MakePart(const FName Name, UMaterialInterface* Material, bool bCollide)
{
	UInstancedStaticMeshComponent* Part = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Part->SetupAttachment(GetRootComponent());
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	if (Material)
	{
		Part->SetMaterial(0, Material);
	}
	Part->SetCollisionProfileName(bCollide ? TEXT("BlockAll") : TEXT("NoCollision"));
	return Part;
}

void AParkLinkFloorShell::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyFixtureMaterial();
}

void AParkLinkFloorShell::BeginPlay()
{
	Super::BeginPlay();
	ApplyFixtureMaterial();
}

void AParkLinkFloorShell::ApplyFixtureMaterial()
{
	// M_PL_Glow is flagged for instanced meshes (the engine's EmissiveMeshMaterial is not, so the game would
	// replace it with the default material on these instanced fixtures).
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ParkLink/Materials/M_PL_Glow.M_PL_Glow"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Glow)
	{
		Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	}
	if (Glow)
	{
		UMaterialInstanceDynamic* Dynamic = UMaterialInstanceDynamic::Create(Glow, this);
		Dynamic->SetVectorParameterValue(TEXT("Color"), LightColor);
		Dynamic->SetScalarParameterValue(TEXT("Intensity"), 3.f);
		LightFixtureMesh->SetMaterial(0, Dynamic);
	}
}

UInstancedStaticMeshComponent* AParkLinkFloorShell::GetPart(EParkLinkShellPart Part) const
{
	switch (Part)
	{
	case EParkLinkShellPart::Floor: return FloorMesh;
	case EParkLinkShellPart::Wall: return WallMesh;
	case EParkLinkShellPart::WallLow: return WallLowMesh;
	case EParkLinkShellPart::Column: return ColumnMesh;
	case EParkLinkShellPart::Railing: return RailingMesh;
	case EParkLinkShellPart::Roof: return RoofMesh;
	case EParkLinkShellPart::LightFixture: return LightFixtureMesh;
	case EParkLinkShellPart::PaintWhite: return PaintWhiteMesh;
	case EParkLinkShellPart::PaintYellow: return PaintYellowMesh;
	case EParkLinkShellPart::HazardYellow: return HazardYellowMesh;
	case EParkLinkShellPart::HazardBlack: return HazardBlackMesh;
	case EParkLinkShellPart::Curb: return CurbMesh;
	}
	return nullptr;
}

void AParkLinkFloorShell::ResetShell()
{
	for (UInstancedStaticMeshComponent* Part : { FloorMesh.Get(), WallMesh.Get(), WallLowMesh.Get(), ColumnMesh.Get(), RailingMesh.Get(),
		RoofMesh.Get(), LightFixtureMesh.Get(), PaintWhiteMesh.Get(), PaintYellowMesh.Get(), HazardYellowMesh.Get(), HazardBlackMesh.Get(), CurbMesh.Get() })
	{
		Part->ClearInstances();
	}
	for (UPointLightComponent* Light : Lights)
	{
		Light->SetVisibility(false);
	}
	UsedLights = 0;
}

void AParkLinkFloorShell::AddBox(EParkLinkShellPart Part, const FBox& LocalBox)
{
	const FVector Size = LocalBox.GetSize();
	if (Size.X <= 1.f || Size.Y <= 1.f || Size.Z <= 0.1f)
	{
		return;
	}
	// Engine cube: 100 cm, centred.
	GetPart(Part)->AddInstance(FTransform(FRotator::ZeroRotator, LocalBox.GetCenter(), Size / 100.f));
}

void AParkLinkFloorShell::AddRotatedBox(EParkLinkShellPart Part, const FVector& Center, const FVector& Size, float Yaw)
{
	GetPart(Part)->AddInstance(FTransform(FRotator(0.f, Yaw, 0.f), Center, Size / 100.f));
}

void AParkLinkFloorShell::AddRamp(const FVector& Start, const FVector& End, float Width, float Thickness)
{
	const FVector Delta = End - Start;
	const float Length = Delta.Size();
	if (Length < 1.f)
	{
		return;
	}
	const FRotator Rotation = Delta.Rotation(); // pitch follows the slope
	const FVector Up = Rotation.RotateVector(FVector::UpVector);
	const FVector Center = (Start + End) * 0.5f - Up * (Thickness * 0.5f);
	FloorMesh->AddInstance(FTransform(Rotation, Center, FVector(Length / 100.f, Width / 100.f, Thickness / 100.f)));
	// Yellow edge lines on the ramp surface.
	for (const float Side : { -1.f, 1.f })
	{
		const FVector Edge = (Start + End) * 0.5f + Rotation.RotateVector(FVector(0.f, Side * (Width * 0.5f - 25.f), 0.6f));
		PaintYellowMesh->AddInstance(FTransform(Rotation, Edge, FVector(Length / 100.f, 0.12f, 0.012f)));
	}
}

void AParkLinkFloorShell::AddCeilingLight(const FVector& LocalPos)
{
	AddBox(EParkLinkShellPart::LightFixture, FBox::BuildAABB(LocalPos, FVector(70.f, 12.f, 4.f)));
	if (UsedLights < Lights.Num())
	{
		UPointLightComponent* Light = Lights[UsedLights++];
		Light->SetRelativeLocation(LocalPos - FVector(0.f, 0.f, 20.f));
		Light->SetIntensity(LightIntensityLumens);
		Light->SetAttenuationRadius(LightRadius);
		Light->SetLightColor(LightColor);
		Light->SetVisibility(true);
	}
}

void AParkLinkFloorShell::SetFloorLabel(const FString& Text, const FVector& LocalPos, const FRotator& LocalRot)
{
	FloorLabel->SetText(FText::FromString(Text));
	FloorLabel->SetRelativeLocationAndRotation(LocalPos, LocalRot);
}

void AParkLinkFloorShell::SetRoofVisible(bool bVisible)
{
	RoofMesh->SetVisibility(bVisible);
	RoofMesh->SetCollisionEnabled(bVisible ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

void AParkLinkFloorShell::SetInteriorLook(bool bInterior)
{
	SetRoofVisible(bInterior);
	auto Show = [](UPrimitiveComponent* Comp, bool bShow)
	{
		Comp->SetVisibility(bShow);
		Comp->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	};
	Show(WallMesh, bInterior);
	Show(WallLowMesh, !bInterior);
}
