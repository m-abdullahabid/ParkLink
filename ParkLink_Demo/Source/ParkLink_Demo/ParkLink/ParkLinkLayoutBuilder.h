// ParkLink - builds the car park: a stacked multi-floor building with bays in rows and auto-assigned device IDs.
//
// Drop one in a level, set the floors, press "Build Layout" in the Details panel.
// Each floor gets a concrete shell (slab, walls, columns, lights), ramps connect stacked floors,
// and the ground floor gets an entrance with gates and LPR cameras.
// At runtime it also controls which floor is shown (cutaway view) and whether roofs are visible.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ParkLinkLayoutBuilder.generated.h"

class AParkLinkFloorShell;
class AParkLinkSensorBase;

USTRUCT(BlueprintType)
struct PARKLINK_DEMO_API FParkLinkFloorLayout
{
	GENERATED_BODY()

	/** Prefix of every ID on this floor, e.g. "B1" -> "B1-BAY-001". */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FString FloorId = TEXT("GF");

	/** Offset of this floor from the builder. Stack floors with Z (e.g. B1 = -FloorHeight). */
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

	/** Street entrance + entry/exit barriers + LPR cameras (FloorId-GATE-IN/OUT, FloorId-LPR-IN/OUT). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	bool bHasGates = false;

	/** Display name in the HUD floor selector, e.g. "Ground floor". Empty = FloorId. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink")
	FString DisplayName;
};

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkLayoutBuilder : public AActor
{
	GENERATED_BODY()

public:
	AParkLinkLayoutBuilder();

	/** First builder in the world (there is normally exactly one). */
	static AParkLinkLayoutBuilder* Find(const UObject* WorldContext);

	/** Defaults match Tools/config.yaml: GF on top, B1 below. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	TArray<FParkLinkFloorLayout> Floors;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float BayWidth = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float BayDepth = 520.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float AisleWidth = 700.f;

	/** Height at which ceiling devices (CO sensors, cameras) are mounted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Layout")
	float CeilingHeight = 300.f;

	/** Floor to floor height (walls are this tall minus the slab). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float FloorHeight = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float SlabThickness = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float WallThickness = 30.f;

	/** Extra floor around the bays (gates, panic buttons, ramp). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float Margin = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float RampWidth = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	float RampLength = 3000.f;

	/** A column every N bays along the rows. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building", meta = (ClampMin = "1"))
	int32 ColumnEveryNBays = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Building")
	bool bBuildShell = true;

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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Classes")
	TSubclassOf<AParkLinkFloorShell> ShellClass;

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

	// ---------------------------------------------------------------- floors at runtime

	/** Floor IDs from bottom to top (e.g. B1, GF). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	TArray<FString> GetFloorIdsBottomToTop() const;

	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FString GetFloorDisplayName(const FString& FloorId) const;

	/** Cutaway: show this floor and everything below it, hide the floors above. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Floors")
	void SetFocusedFloor(const FString& FloorId);

	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FString GetFocusedFloor() const { return FocusedFloor; }

	/** Walk mode shows every floor and the roof; orbit mode uses the cutaway. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Floors")
	void SetInteriorMode(bool bInterior);

	/** World-space centre of a floor, at floor level. */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FVector GetFloorCenter(const FString& FloorId) const;

	/** Good place to stand on a floor (start of the main aisle, facing in). */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FTransform GetFloorSpawnPoint(const FString& FloorId) const;

	/** Closest point in an aisle (good place to stand) on the floor at that height. */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FVector GetNearestAislePoint(const FVector& WorldLocation) const;

	/** Driving route from the entrance (after the gates) to a world location, e.g. a bay:
	 *  along the side lane and aisles, down the ramp(s) for lower floors. World points, just above the floor. */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	TArray<FVector> GetRouteTo(const FVector& TargetWorld) const;

	/** Which floor a world Z belongs to. */
	UFUNCTION(BlueprintPure, Category = "ParkLink|Floors")
	FString GetFloorAtHeight(float WorldZ) const;

protected:
	virtual void BeginPlay() override;

private:
	void BuildFloor(const FParkLinkFloorLayout& Floor);
	void BuildShell(const FParkLinkFloorLayout& Floor, const FParkLinkFloorLayout* FloorAbove, const FParkLinkFloorLayout* FloorBelow);
	AActor* SpawnDevice(TSubclassOf<AParkLinkSensorBase> Class, const FString& DeviceId, const FString& FloorId, const FString& SubFolder,
		const FVector& LocalPos, float Yaw, TFunction<void(AParkLinkSensorBase*)> Configure = nullptr);
	void Track(AActor* Actor, const FString& FloorId, const FString& SubFolder, const FString& Label);
	void ApplyFloorVisibility();

	const FParkLinkFloorLayout* FindFloor(const FString& FloorId) const;
	TArray<const FParkLinkFloorLayout*> GetFloorsBottomToTop() const;

	/** Bay rows only, in floor-local space (no Offset). */
	FBox GetFloorBayBox(const FParkLinkFloorLayout& Floor) const;
	/** Whole slab, in floor-local space. */
	FBox GetFloorSlabBox(const FParkLinkFloorLayout& Floor) const;
	/** Ramp strip (XY) going down from this floor, in floor-local space. */
	FBox GetRampBox(const FParkLinkFloorLayout& Floor) const;
	int32 GetRowCount(const FParkLinkFloorLayout& Floor) const;
	float GetRowY(int32 Row) const;
	float GetAisleY(int32 Aisle) const;

	static FName FloorTag(const FString& FloorId);
	static FString FloorOfActor(const AActor* Actor);

	FString FocusedFloor;
	bool bInteriorMode = false;
};
