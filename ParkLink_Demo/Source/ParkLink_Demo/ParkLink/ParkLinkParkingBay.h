// ParkLink - one parking bay: coloured floor marking, status lamp, and a car that appears when occupied.

#pragma once

#include "CoreMinimal.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkParkingBay.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UMeshComponent;

/** One car look. Set either StaticMesh or SkeletalMesh (ref pose is used, no animation). */
USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkCarModel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TObjectPtr<UStaticMesh> StaticMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TObjectPtr<USkeletalMesh> SkeletalMesh;

	/** Optional second static part in the same space as StaticMesh (e.g. glass). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TObjectPtr<UStaticMesh> ExtraMesh;

	/** Optional wheel mesh placed at WheelPositions (in StaticMesh space). Wheels with Y < 0 are turned 180 degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TObjectPtr<UStaticMesh> WheelMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	TArray<FVector> WheelPositions;

	/** Vector parameter used for the paint colour (only materials that have it are tinted). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FName PaintParameter = TEXT("PaintColor");

	/** Mesh rotation inside the bay. Meshes facing +X need yaw -90 (nose towards the wall). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FRotator Rotation = FRotator(0.f, -90.f, 0.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	float Scale = 1.f;
};

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkParkingBay : public AParkLinkSensorBase
{
	GENERATED_BODY()

public:
	AParkLinkParkingBay();

	/** Coloured floor marking (green free / red occupied / amber overstay). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> Marking;

	/** Parent of the car meshes: hidden when free. Replace the meshes in a BP child for a real car. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<USceneComponent> CarRoot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> CarBody;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> CarCabin;

	/** Real car mesh (static models). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> CarStaticMesh;

	/** Second part of static models (glass). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UStaticMeshComponent> CarExtraMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TArray<TObjectPtr<UStaticMeshComponent>> CarWheels;

	/** Real car mesh (skeletal models, shown in their reference pose). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<USkeletalMeshComponent> CarSkeletalMesh;

	/** Number plate floating above the parked car. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Components")
	TObjectPtr<UTextRenderComponent> PlateLabel;

	/** Bay size in cm: X = width, Y = depth (car points along Y). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Bay")
	FVector2D BaySize = FVector2D(260.f, 520.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor FreeColor = FLinearColor(0.05f, 0.8f, 0.25f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor OccupiedColor = FLinearColor(0.9f, 0.05f, 0.05f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	FLinearColor OverstayColor = FLinearColor(1.0f, 0.6f, 0.0f);

	/** Random car paint colours (picked from the plate, so the same car keeps its colour). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	TArray<FLinearColor> CarColors;

	/** Use CarModels; when off (or empty) the simple box car is shown. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	bool bUseCarModels = true;

	/** Car looks; each plate always gets the same model and colour. Defaults: Epic template cars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	TArray<FParkLinkCarModel> CarModels;

	/** Seconds for the car to drive in / out of the bay. 0 = pop instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float CarAnimSeconds = 1.2f;

	/** Always show the plate above parked cars (otherwise only on hover / selection). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	bool bShowPlate = false;

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	bool IsOccupied() const { return bHasState && CurrentState.IsOccupied(); }

	UFUNCTION(BlueprintPure, Category = "ParkLink")
	FString GetPlate() const { return IsOccupied() ? CurrentState.Plate : FString(); }

	/** Highlight this bay (Find My Car). Pulses until cleared. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink")
	void SetHighlighted(bool bNewHighlighted);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual FLinearColor GetStatusColor() const override;
	virtual void RefreshVisuals() override;
	virtual FString GetLabelText() const override;
	virtual bool NeedsTick() const override;
	virtual void OnHoverChanged_Implementation(bool bNowHovered) override;
public:
	virtual void SetLabelsVisible(bool bVisible) override;
	virtual void FaceCamera(const FVector& CameraLocation, float MaxDistance, bool bOnShownFloor = true) override;
protected:

	void LayoutComponents();
	void SetCarVisible(bool bVisible);
	void ApplyCarModel(const FString& Plate);
	void PaintMesh(UMeshComponent* Mesh, FName Parameter, const FLinearColor& Color);

	/** -1 = box car, otherwise index into CarModels. */
	int32 ActiveModel = -1;

	/** 0 = car out of the bay (in the aisle), 1 = parked. */
	float CarAlpha = 0.f;
	float CarTarget = 0.f;
	bool bHighlighted = false;
	FString ShownPlate;
};
