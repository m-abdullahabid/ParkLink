// ParkLink - simple canvas HUD: connection, free spaces per floor, alarms, selected device.
// Works with zero assets. A branded UMG HUD can replace it on Day 3 (all data is on UParkLinkSubsystem).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "ParkLinkHUD.generated.h"

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FString Title = TEXT("PARKLINK");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FString Subtitle = TEXT("Live parking digital twin");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	bool bShowControlsHint = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FLinearColor AccentColor = FLinearColor(0.1f, 0.6f, 1.0f);

private:
	void DrawPanel(float X, float Y, float W, float H, const FLinearColor& Color = FLinearColor(0.02f, 0.03f, 0.05f, 0.78f));
	float DrawLine(const FString& Text, float X, float Y, const FLinearColor& Color, class UFont* Font, float Scale);
	FVector2D Measure(const FString& Text, class UFont* Font, float Scale);

	float UIScale = 1.f;
};
