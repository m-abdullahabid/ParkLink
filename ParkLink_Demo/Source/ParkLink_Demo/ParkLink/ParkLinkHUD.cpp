// ParkLink - simple canvas HUD.

#include "ParkLinkHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"

namespace
{
	const FLinearColor TextColor(0.92f, 0.95f, 1.f);
	const FLinearColor DimColor(0.55f, 0.6f, 0.68f);
	const FLinearColor FreeColor(0.1f, 0.85f, 0.35f);
	const FLinearColor BusyColor(0.95f, 0.15f, 0.15f);
}

void AParkLinkHUD::DrawPanel(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, X, Y, W, H);
}

FVector2D AParkLinkHUD::Measure(const FString& Text, UFont* Font, float Scale)
{
	float W = 0.f, H = 0.f;
	GetTextSize(Text, W, H, Font, Scale);
	return FVector2D(W, H);
}

float AParkLinkHUD::DrawLine(const FString& Text, float X, float Y, const FLinearColor& Color, UFont* Font, float Scale)
{
	DrawText(Text, Color, X, Y, Font, Scale);
	return Measure(Text, Font, Scale).Y;
}

void AParkLinkHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas || !GEngine)
	{
		return;
	}
	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}

	UIScale = FMath::Max(0.6f, Canvas->ClipY / 1080.f);
	UFont* Large = GEngine->GetLargeFont();
	UFont* Medium = GEngine->GetMediumFont();
	UFont* Small = GEngine->GetSmallFont();
	const float S = UIScale;
	const float Pad = 14.f * S;
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;

	// ---------------------------------------------------------- top-left: occupancy
	{
		const TArray<FParkLinkFloorSummary> Floors = Subsystem->GetFloorSummaries();
		const float W = 340.f * S;
		const float RowH = 34.f * S;
		const float H = Pad * 2 + 70.f * S + RowH * (Floors.Num() + 1);
		float X = 20.f * S, Y = 20.f * S;
		DrawPanel(X, Y, W, H);
		DrawRect(AccentColor, X, Y, 4.f * S, H);

		float CY = Y + Pad;
		CY += DrawLine(Title, X + Pad, CY, TextColor, Large, 1.2f * S);
		DrawLine(Subtitle, X + Pad, CY, DimColor, Small, 1.0f * S);

		const bool bLive = Subsystem->IsConnected();
		const FString Status = bLive ? TEXT("LIVE") : TEXT("OFFLINE - reconnecting");
		const FLinearColor StatusColor = bLive ? FreeColor : BusyColor;
		const FVector2D StatusSize = Measure(Status, Small, 1.0f * S);
		const float Blink = bLive ? (0.6f + 0.4f * FMath::Sin(Time * 3.f)) : 1.f;
		DrawRect(StatusColor * Blink, X + W - Pad - StatusSize.X - 16.f * S, Y + Pad + 6.f * S, 9.f * S, 9.f * S);
		DrawText(Status, StatusColor, X + W - Pad - StatusSize.X, Y + Pad, Small, 1.0f * S);

		CY = Y + Pad + 64.f * S;
		int32 TotalFree = 0, Total = 0;
		for (const FParkLinkFloorSummary& Floor : Floors)
		{
			TotalFree += Floor.Free;
			Total += Floor.Total;
			DrawText(Floor.Floor, TextColor, X + Pad, CY, Medium, 1.0f * S);
			const FString Count = FString::Printf(TEXT("%d free / %d"), Floor.Free, Floor.Total);
			DrawText(Count, Floor.Free > 0 ? FreeColor : BusyColor, X + Pad + 50.f * S, CY, Medium, 1.0f * S);

			// Occupancy bar
			const float BarX = X + Pad + 200.f * S;
			const float BarW = W - Pad - (BarX - X);
			const float BarY = CY + 8.f * S;
			const float Fill = Floor.Total > 0 ? float(Floor.Occupied) / Floor.Total : 0.f;
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BarX, BarY, BarW, 10.f * S);
			DrawRect(FLinearColor::LerpUsingHSV(FreeColor, BusyColor, Fill), BarX, BarY, BarW * Fill, 10.f * S);
			CY += RowH;
		}
		if (Floors.Num() == 0)
		{
			DrawText(bLive ? TEXT("Waiting for data...") : TEXT("Start: python -m bridge"), DimColor, X + Pad, CY, Medium, 1.0f * S);
		}
		else
		{
			DrawText(FString::Printf(TEXT("TOTAL  %d free / %d"), TotalFree, Total), TextColor, X + Pad, CY, Medium, 1.0f * S);
		}
	}

	// --------------------------------------------------------- top-right: alarms
	{
		const TArray<FParkLinkAlarm> Alarms = Subsystem->GetActiveAlarms();
		if (Alarms.Num() > 0)
		{
			const float W = 460.f * S;
			const float ItemH = 58.f * S;
			const int32 Shown = FMath::Min(Alarms.Num(), 6);
			const float X = Canvas->ClipX - W - 20.f * S;
			float Y = 20.f * S;
			const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 6.f);
			DrawPanel(X, Y, W, 36.f * S, FLinearColor(0.6f * Pulse, 0.02f, 0.02f, 0.9f));
			DrawText(FString::Printf(TEXT("ACTIVE ALARMS (%d)"), Alarms.Num()), TextColor, X + Pad, Y + 6.f * S, Medium, 1.0f * S);
			Y += 40.f * S;
			for (int32 Index = 0; Index < Shown; ++Index)
			{
				const FParkLinkAlarm& Alarm = Alarms[Index];
				DrawPanel(X, Y, W, ItemH - 4.f * S);
				DrawRect(BusyColor, X, Y, 4.f * S, ItemH - 4.f * S);
				const FString Time8 = Alarm.Timestamp.Len() >= 19 ? Alarm.Timestamp.Mid(11, 8) : Alarm.Timestamp;
				DrawText(FString::Printf(TEXT("%s   %s UTC"), *Alarm.Reason.ToUpper(), *Time8), BusyColor, X + Pad, Y + 5.f * S, Small, 1.0f * S);
				DrawText(Alarm.Message, TextColor, X + Pad, Y + 26.f * S, Small, 1.0f * S);
				Y += ItemH;
			}
		}
	}

	// ----------------------------------------------------- bottom-left: selection
	if (AParkLinkSensorBase* Selected = Subsystem->GetSelectedSensor())
	{
		TArray<FString> Lines;
		Selected->GetInfoText().ToString().ParseIntoArrayLines(Lines);
		float W = 300.f * S;
		for (const FString& Line : Lines)
		{
			W = FMath::Max(W, Measure(Line, Small, 1.0f * S).X + Pad * 2);
		}
		const float LineH = 22.f * S;
		const float H = Pad * 2 + LineH * Lines.Num() + 10.f * S;
		const float X = 20.f * S;
		const float Y = Canvas->ClipY - H - 60.f * S;
		DrawPanel(X, Y, W, H);
		DrawRect(Selected->IsInAlarm() ? BusyColor : AccentColor, X, Y, 4.f * S, H);
		float CY = Y + Pad;
		for (int32 Index = 0; Index < Lines.Num(); ++Index)
		{
			const bool bHeader = Index == 0;
			const bool bAlarmLine = Lines[Index].StartsWith(TEXT("ALARM"));
			DrawText(Lines[Index], bAlarmLine ? BusyColor : (bHeader ? TextColor : DimColor), X + Pad, CY, bHeader ? Medium : Small, 1.0f * S);
			CY += LineH + (bHeader ? 10.f * S : 0.f);
		}
	}

	// ---------------------------------------------------------- bottom: controls
	if (bShowControlsHint)
	{
		const FString Hint = TEXT("WASD pan  |  Q/E rotate  |  Right-drag orbit  |  Wheel zoom  |  Click a device  |  F focus  |  Home overview");
		const FVector2D Size = Measure(Hint, Small, 1.0f * S);
		DrawText(Hint, DimColor, (Canvas->ClipX - Size.X) * 0.5f, Canvas->ClipY - Size.Y - 16.f * S, Small, 1.0f * S);
	}
}
