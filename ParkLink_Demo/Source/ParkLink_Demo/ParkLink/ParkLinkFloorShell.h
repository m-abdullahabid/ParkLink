// ParkLink - the concrete shell of one parking floor: asphalt slab, walls, columns, ceiling lights, ramp, roof,
// plus the painted markings (bay lines, direction arrows, wheel stops, hazard stripes, crossing).
// Spawned and filled by AParkLinkLayoutBuilder. Everything is instanced cubes, so it is cheap; structural parts
// collide (walk mode uses them for floors, walls and the ramp), markings do not.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ParkLinkFloorShell.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPointLightComponent;
class UTextRenderComponent;

UENUM(BlueprintType)
enum class EParkLinkShellPart : uint8
{
	Floor,
	Wall,
	/** Low parapet version of the walls, shown in the orbit view so you can see into the floor. */
	WallLow,
	Column,
	Railing,
	Roof,
	LightFixture,
	PaintWhite,
	PaintYellow,
	HazardYellow,
	HazardBlack,
	Curb,
};

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkFloorShell : public AActor
{
	GENERATED_BODY()

public:
	AParkLinkFloorShell();

	static constexpr int32 MaxLights = 16;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink")
	FString FloorId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> FloorMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> WallMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> WallLowMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> ColumnMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> RailingMesh;

	/** Ceiling of the top floor. Hidden in the orbit (cutaway) view, shown in walk mode. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> RoofMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> LightFixtureMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> PaintWhiteMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> PaintYellowMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> HazardYellowMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> HazardBlackMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UInstancedStaticMeshComponent> CurbMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TArray<TObjectPtr<UPointLightComponent>> Lights;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UTextRenderComponent> FloorLabel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float LightIntensityLumens = 3500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float LightRadius = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor LightColor = FLinearColor(1.f, 0.95f, 0.85f);

	/** Remove every instance and light. */
	void ResetShell();

	/** Add an axis-aligned box (actor-local cm). */
	void AddBox(EParkLinkShellPart Part, const FBox& LocalBox);

	/** Add a box of Size (cm) centred at Center, turned by Yaw degrees around Z. */
	void AddRotatedBox(EParkLinkShellPart Part, const FVector& Center, const FVector& Size, float Yaw);

	/** Add a sloped slab whose TOP surface runs from Start to End (actor-local), Width across, Thickness down. */
	void AddRamp(const FVector& Start, const FVector& End, float Width, float Thickness);

	/** Ceiling light: a glowing fixture, and a real point light while lights are left. */
	void AddCeilingLight(const FVector& LocalPos);

	void SetFloorLabel(const FString& Text, const FVector& LocalPos, const FRotator& LocalRot);

	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetRoofVisible(bool bVisible);

	/** Interior look = full walls + roof (walk mode). Exterior = parapet walls, no roof (orbit view). */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetInteriorLook(bool bInterior);

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

	UInstancedStaticMeshComponent* GetPart(EParkLinkShellPart Part) const;
	UInstancedStaticMeshComponent* MakePart(const FName Name, UMaterialInterface* Material, bool bCollide);
	void ApplyFixtureMaterial();

	int32 UsedLights = 0;
};
