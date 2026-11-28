// ParkLink - one parking bay: coloured floor marking, status lamp, and a car that appears when occupied.

#pragma once

#include "CoreMinimal.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkParkingBay.generated.h"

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

	/** Seconds for the car to drive in / out of the bay. 0 = pop instantly. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	float CarAnimSeconds = 1.2f;

	/** Show the plate text above parked cars. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Visuals")
	bool bShowPlate = true;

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

	void LayoutComponents();
	void SetCarVisible(bool bVisible);

	/** 0 = car out of the bay (in the aisle), 1 = parked. */
	float CarAlpha = 0.f;
	float CarTarget = 0.f;
	bool bHighlighted = false;
	FString ShownPlate;
};
