// ParkLink - places bays in rows and auto-assigns device IDs.
//
// Drop one in a level, set the floors, press "Build Layout" in the Details panel.
// The generated actors are attached to the builder (move the builder to move everything).
// If a level has no ParkLink devices at all, the game mode spawns one at runtime instead.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ParkLinkLayoutBuilder.generated.h"

class AParkLinkSensorBase;
class UMaterialInterface;

USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkFloorLayout
{
	GENERATED_BODY()

	/** Prefix of every ID on this floor, e.g. "B1" -> "B1-BAY-001". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FString FloorId = TEXT("GF");

	/** Offset of this floor from the builder (floors sit side by side by default). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FVector Offset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "0"))
	int32 BayCount = 60;

	/** Bays per row. 15 = one row per zone in the simulator. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "1"))
	int32 BaysPerRow = 15;

	/** First bay number (usually 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "0"))
	int32 FirstBayNumber = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "0"))
	int32 COSensors = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "0"))
	int32 Cameras = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink", meta = (ClampMin = "0"))
	int32 PanicButtons = 1;

	/** Entry/exit barriers + LPR cameras (FloorId-GATE-IN/OUT, FloorId-LPR-IN/OUT). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	bool bHasGates = false;
};

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkLayoutBuilder : public AActor
{
	GENERATED_BODY()

public:
	AParkLinkLayoutBuilder();

	/** Defaults match Tools/config.yaml (GF + B1, 60 bays each). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	TArray<FParkLinkFloorLayout> Floors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float BayWidth = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float BayDepth = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float AisleWidth = 700.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float CeilingHeight = 300.f;

	/** Extra floor around the bays (also where gates and panic buttons go). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float Margin = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	bool bSpawnFloorSlabs = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	TObjectPtr<UMaterialInterface> SlabMaterial;

	// Classes to spawn: swap in your Blueprint children (BP_ParkingBay, ...) here.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> BayClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> COSensorClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> CCTVClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> PanicButtonClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> GateClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkSensorBase> LPRCameraClass;

	/** Build at BeginPlay if this builder has not been built in the editor. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	bool bBuildOnBeginPlayIfEmpty = true;

	/** Actors created by the last build. */
	UPROPERTY(VisibleInstanceOnly, Category = "ParkLink|Layout")
	TArray<TObjectPtr<AActor>> GeneratedActors;

	/** Delete the old layout and spawn a new one. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "ParkLink|Layout")
	void BuildLayout();

	/** Delete everything this builder spawned. */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "ParkLink|Layout")
	void ClearLayout();

	/** World-space box around all floors (used to frame the camera). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Layout")
	FBox GetLayoutBounds() const;

protected:
	virtual void BeginPlay() override;

private:
	void BuildFloor(const FParkLinkFloorLayout& Floor);
	AActor* SpawnDevice(TSubclassOf<AParkLinkSensorBase> Class, const FString& DeviceId, const FString& Folder, const FVector& LocalPos, float Yaw,
		TFunction<void(AParkLinkSensorBase*)> Configure = nullptr);
	void SpawnSlab(const FParkLinkFloorLayout& Floor, const FBox& LocalBox);
	void Track(AActor* Actor, const FString& Folder, const FString& Label);

	/** Bay rows only, in floor-local space. */
	FBox GetFloorBayBox(const FParkLinkFloorLayout& Floor) const;
	int32 GetRowCount(const FParkLinkFloorLayout& Floor) const;
	float GetRowY(int32 Row) const;
	float GetAisleY(int32 Aisle) const;
};
