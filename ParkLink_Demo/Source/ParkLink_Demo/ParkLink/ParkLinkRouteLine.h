// ParkLink - animated route on the floor (Find My Car): glowing dashes flowing along a polyline, plus a
// bobbing marker at the destination.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ParkLinkRouteLine.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkRouteLine : public AActor
{
	GENERATED_BODY()

public:
	AParkLinkRouteLine();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Route")
	TObjectPtr<UInstancedStaticMeshComponent> Dashes;

	/** Glowing marker hovering over the destination. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ParkLink|Route")
	TObjectPtr<UStaticMeshComponent> Marker;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Route")
	FLinearColor Color = FLinearColor(0.05f, 0.75f, 1.f);

	/** Distance between dash starts (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Route")
	float Spacing = 90.f;

	/** Flow speed along the route (cm/s). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|Route")
	float FlowSpeed = 220.f;

	/** World-space points; the dashes run from the first to the last. */
	UFUNCTION(BlueprintCallable, Category = "ParkLink|Route")
	void SetRoute(const TArray<FVector>& WorldPoints);

	UFUNCTION(BlueprintCallable, Category = "ParkLink|Route")
	void ClearRoute();

	UFUNCTION(BlueprintPure, Category = "ParkLink|Route")
	bool HasRoute() const { return Points.Num() >= 2; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	void Layout();

	TArray<FVector> Points;
	TArray<float> Cumulative; // distance at each point
	float TotalLength = 0.f;
	float Phase = 0.f;
	float Time = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DashMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MarkerMaterial;
};
