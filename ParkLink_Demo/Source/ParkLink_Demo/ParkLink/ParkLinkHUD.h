// ParkLink - canvas HUD: connection, floor selector with free spaces, alarms, selected device,
// and a crosshair + device tooltip in walk mode.
// Text uses the Slate default font at real sizes (crisp at any resolution). Works with zero assets.

#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/HUD.h"
#include "ParkLinkHUD.generated.h"

class UParkLinkSubsystem;

UCLASS(Blueprintable)
class PARKLINK_DEMO_API AParkLinkHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
	virtual void NotifyHitBoxClick(FName BoxName) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FString Title = TEXT("PARKLINK");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FString Subtitle = TEXT("Live parking digital twin");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	bool bShowControlsHint = true;

	/** Overall HUD size (text + panels). 1 = designed for 1080p at 100%. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD", meta = (ClampMin = "0.5", ClampMax = "3.0"))
	float HUDScale = 1.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ParkLink|HUD")
	FLinearColor AccentColor = FLinearColor(0.1f, 0.6f, 1.0f);

private:
	FSlateFontInfo Font(float Size, bool bBold = false) const;
	/** Draw text with a soft shadow; returns its size. */
	FVector2D Text(const FString& String, float X, float Y, const FLinearColor& Color, const FSlateFontInfo& FontInfo);
	FVector2D Measure(const FString& String, const FSlateFontInfo& FontInfo) const;
	void Panel(float X, float Y, float W, float H, const FLinearColor& Color = FLinearColor(0.02f, 0.03f, 0.05f, 0.82f));

	void DrawFloorPanel(UParkLinkSubsystem* Subsystem, float Time);
	void DrawAlarms(UParkLinkSubsystem* Subsystem, float Time);
	void DrawSelection(UParkLinkSubsystem* Subsystem);
	void DrawWalkOverlay();
	void DrawHint();
	void DrawFeedPanel();
	void DrawFindCar();

	/** Pixels per design unit (resolution * HUDScale). */
	float S = 1.f;
};
