// ParkLink - canvas HUD.

#include "ParkLinkHUD.h"

#include "Algo/Reverse.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "ParkLinkLayoutBuilder.h"
#include "ParkLinkPlayerController.h"
#include "ParkLinkSensorBase.h"
#include "ParkLinkSubsystem.h"
#include "ParkLinkWalker.h"
#include "Rendering/SlateRenderer.h"

namespace
{
	const FLinearColor TextColor(0.95f, 0.97f, 1.f);
	const FLinearColor DimColor(0.62f, 0.67f, 0.75f);
	const FLinearColor FreeColor(0.15f, 0.9f, 0.4f);
	const FLinearColor BusyColor(1.f, 0.25f, 0.22f);
	const TCHAR* FloorBoxPrefix = TEXT("Floor_");

	// Design font sizes (Slate points at 1080p, before HUDScale).
	constexpr float TitleSize = 20.f;
	constexpr float HeadSize = 15.f;
	constexpr float BodySize = 12.f;
	constexpr float SmallSize = 10.f;
}

// --------------------------------------------------------------------- helpers

FSlateFontInfo AParkLinkHUD::Font(float Size, bool bBold) const
{
	// Canvas text needs a UFont behind the Slate font info: the engine Roboto (runtime-cached, crisp at any size).
	const UFont* Roboto = GEngine ? GEngine->GetMediumFont() : nullptr;
	return FSlateFontInfo(Roboto, FMath::Max(6, FMath::RoundToInt(Size * S)), bBold ? TEXT("Bold") : TEXT("Regular"));
}

FVector2D AParkLinkHUD::Measure(const FString& String, const FSlateFontInfo& FontInfo) const
{
	if (FSlateApplication::IsInitialized())
	{
		return FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(String, FontInfo);
	}
	return FVector2D(String.Len() * FontInfo.Size * 0.6f, FontInfo.Size * 1.3f);
}

FVector2D AParkLinkHUD::Text(const FString& String, float X, float Y, const FLinearColor& Color, const FSlateFontInfo& FontInfo)
{
	FCanvasTextItem Item(FVector2D(X, Y), FText::FromString(String), FontInfo, Color);
	Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.7f), FVector2D(1.f, 1.f));
	Canvas->DrawItem(Item);
	return Measure(String, FontInfo);
}

void AParkLinkHUD::Panel(float X, float Y, float W, float H, const FLinearColor& Color)
{
	DrawRect(Color, X, Y, W, H);
}

void AParkLinkHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	UParkLinkSubsystem* Subsystem = UParkLinkSubsystem::Get(this);
	if (!Subsystem)
	{
		return;
	}
	S = FMath::Max(0.6f, Canvas->ClipY / 1080.f) * HUDScale;
	const float Time = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;

	DrawFloorPanel(Subsystem, Time);
	DrawAlarms(Subsystem, Time);
	DrawSelection(Subsystem);
	DrawWalkOverlay();

	const AParkLinkPlayerController* PC = Cast<AParkLinkPlayerController>(GetOwningPlayerController());
	const FString Caption = PC ? PC->GetTourCaption() : FString();
	if (!Caption.IsEmpty())
	{
		const FSlateFontInfo CaptionFont = Font(17.f, true);
		const FVector2D Size = Measure(Caption, CaptionFont);
		const float PadX = 26.f * S, PadY = 14.f * S;
		const float X = (Canvas->ClipX - Size.X) * 0.5f;
		const float Y = Canvas->ClipY - Size.Y - PadY - 40.f * S;
		Panel(X - PadX, Y - PadY, Size.X + PadX * 2, Size.Y + PadY * 2, FLinearColor(0.01f, 0.02f, 0.04f, 0.85f));
		DrawRect(AccentColor, X - PadX, Y - PadY, Size.X + PadX * 2, 3.f * S);
		Text(Caption, X, Y, TextColor, CaptionFont);
	}
	else
	{
		DrawHint();
	}
}

// ------------------------------------------------------------- floors + occupancy

void AParkLinkHUD::DrawFloorPanel(UParkLinkSubsystem* Subsystem, float Time)
{
	const FSlateFontInfo TitleFont = Font(TitleSize, true);
	const FSlateFontInfo HeadFont = Font(HeadSize, true);
	const FSlateFontInfo BodyFont = Font(BodySize);
	const FSlateFontInfo SmallFont = Font(SmallSize);
	const float Pad = 14.f * S;

	// Rows top floor first (like a lift panel). Floors come from the builder, counts from the bridge.
	const AParkLinkLayoutBuilder* Builder = AParkLinkLayoutBuilder::Find(this);
	const AParkLinkPlayerController* PC = Cast<AParkLinkPlayerController>(GetOwningPlayerController());
	const FString CurrentFloor = PC ? PC->GetCurrentFloor() : FString();
	TArray<FString> FloorIds = Builder ? Builder->GetFloorIdsBottomToTop() : TArray<FString>();
	Algo::Reverse(FloorIds);

	TMap<FString, FParkLinkFloorSummary> Summaries;
	for (const FParkLinkFloorSummary& Summary : Subsystem->GetFloorSummaries())
	{
		Summaries.Add(Summary.Floor, Summary);
		FloorIds.AddUnique(Summary.Floor);
	}

	const float TitleH = Measure(Title, TitleFont).Y;
	const float SubH = Measure(Subtitle, SmallFont).Y;
	const float RowH = Measure(TEXT("GF"), HeadFont).Y + Measure(TEXT("Ground"), SmallFont).Y + 12.f * S;
	const float TotalH = Measure(TEXT("TOTAL"), BodyFont).Y;
	const float W = 340.f * S;
	const float H = Pad + TitleH + SubH + 12.f * S + RowH * FloorIds.Num() + TotalH + Pad;
	const float X = 20.f * S, Y = 20.f * S;
	Panel(X, Y, W, H);
	DrawRect(AccentColor, X, Y, 4.f * S, H);

	float CY = Y + Pad;
	Text(Title, X + Pad, CY, TextColor, TitleFont);
	const bool bLive = Subsystem->IsConnected();
	const FString Status = bLive ? TEXT("LIVE") : TEXT("OFFLINE");
	const FLinearColor StatusColor = bLive ? FreeColor : BusyColor;
	const FVector2D StatusSize = Measure(Status, Font(BodySize, true));
	const float Blink = bLive ? (0.6f + 0.4f * FMath::Sin(Time * 3.f)) : 1.f;
	const float Dot = 10.f * S;
	DrawRect(StatusColor * Blink, X + W - Pad - StatusSize.X - Dot - 6.f * S, CY + (StatusSize.Y - Dot) * 0.5f, Dot, Dot);
	Text(Status, X + W - Pad - StatusSize.X, CY, StatusColor, Font(BodySize, true));
	CY += TitleH;
	Text(bLive ? Subtitle : FString(TEXT("Reconnecting to bridge...")), X + Pad, CY, bLive ? DimColor : BusyColor, SmallFont);
	CY += SubH + 12.f * S;

	int32 TotalFree = 0, Total = 0;
	for (const FString& FloorId : FloorIds)
	{
		const FParkLinkFloorSummary* Summary = Summaries.Find(FloorId);
		const bool bCurrent = FloorId == CurrentFloor;
		const float RowTop = CY - 4.f * S;
		if (bCurrent)
		{
			DrawRect(FLinearColor(AccentColor.R, AccentColor.G, AccentColor.B, 0.28f), X + 6.f * S, RowTop, W - 12.f * S, RowH - 2.f * S);
			DrawRect(AccentColor, X + 6.f * S, RowTop, 3.f * S, RowH - 2.f * S);
		}
		// Clickable row (orbit mode shows the mouse cursor).
		AddHitBox(FVector2D(X + 6.f * S, RowTop), FVector2D(W - 12.f * S, RowH - 2.f * S), FName(*(FString(FloorBoxPrefix) + FloorId)), true);

		const float NameX = X + Pad + 6.f * S;
		const float CountX = NameX + 52.f * S;
		const FVector2D IdSize = Text(FloorId, NameX, CY, bCurrent ? TextColor : DimColor, HeadFont);
		const FString Name = Builder ? Builder->GetFloorDisplayName(FloorId) : FloorId;
		Text(Name, CountX, CY + IdSize.Y - 2.f * S, DimColor, SmallFont);
		if (Summary)
		{
			TotalFree += Summary->Free;
			Total += Summary->Total;
			const FString Count = FString::Printf(TEXT("%d free / %d"), Summary->Free, Summary->Total);
			Text(Count, CountX, CY, Summary->Free > 0 ? FreeColor : BusyColor, Font(BodySize, true));

			const float BarX = X + W - Pad - 100.f * S;
			const float BarW = 100.f * S;
			const float BarY = CY + 6.f * S;
			const float Fill = Summary->Total > 0 ? float(Summary->Occupied) / Summary->Total : 0.f;
			DrawRect(FLinearColor(1.f, 1.f, 1.f, 0.12f), BarX, BarY, BarW, 10.f * S);
			DrawRect(FLinearColor::LerpUsingHSV(FreeColor, BusyColor, Fill), BarX, BarY, BarW * Fill, 10.f * S);
		}
		CY += RowH;
	}
	if (Summaries.Num() == 0)
	{
		Text(bLive ? TEXT("Waiting for data...") : TEXT("Start: python -m bridge"), X + Pad, CY, DimColor, BodyFont);
	}
	else
	{
		Text(FString::Printf(TEXT("TOTAL   %d free / %d"), TotalFree, Total), X + Pad, CY, TextColor, Font(BodySize, true));
	}
}

void AParkLinkHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	const FString Name = BoxName.ToString();
	if (Name.StartsWith(FloorBoxPrefix))
	{
		if (AParkLinkPlayerController* PC = Cast<AParkLinkPlayerController>(GetOwningPlayerController()))
		{
			PC->GoToFloor(Name.RightChop(FCString::Strlen(FloorBoxPrefix)));
		}
	}
}

// ----------------------------------------------------------------------- alarms

void AParkLinkHUD::DrawAlarms(UParkLinkSubsystem* Subsystem, float Time)
{
	const TArray<FParkLinkAlarm> Alarms = Subsystem->GetActiveAlarms();
	if (Alarms.Num() == 0)
	{
		return;
	}
	const FSlateFontInfo HeadFont = Font(HeadSize, true);
	const FSlateFontInfo ReasonFont = Font(SmallSize, true);
	const FSlateFontInfo BodyFont = Font(BodySize);
	const float Pad = 12.f * S;
	const float W = 440.f * S;
	const float HeaderH = Measure(TEXT("A"), HeadFont).Y + Pad;
	const float ItemH = Measure(TEXT("A"), ReasonFont).Y + Measure(TEXT("A"), BodyFont).Y + Pad * 1.3f;
	const int32 Shown = FMath::Min(Alarms.Num(), 5);
	const float X = Canvas->ClipX - W - 20.f * S;
	float Y = 20.f * S;

	const float Pulse = 0.55f + 0.45f * FMath::Sin(Time * 6.f);
	Panel(X, Y, W, HeaderH, FLinearColor(0.65f * Pulse, 0.03f, 0.03f, 0.92f));
	Text(FString::Printf(TEXT("ACTIVE ALARMS (%d)"), Alarms.Num()), X + Pad, Y + Pad * 0.5f, TextColor, HeadFont);
	Y += HeaderH + 4.f * S;
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const FParkLinkAlarm& Alarm = Alarms[Index];
		Panel(X, Y, W, ItemH - 4.f * S);
		DrawRect(BusyColor, X, Y, 4.f * S, ItemH - 4.f * S);
		const FString Time8 = Alarm.Timestamp.Len() >= 19 ? Alarm.Timestamp.Mid(11, 8) : Alarm.Timestamp;
		const FVector2D ReasonSize = Text(FString::Printf(TEXT("%s    %s UTC"), *Alarm.Reason.ToUpper(), *Time8), X + Pad, Y + Pad * 0.4f, BusyColor, ReasonFont);
		Text(Alarm.Message, X + Pad, Y + Pad * 0.4f + ReasonSize.Y, TextColor, BodyFont);
		Y += ItemH;
	}
	if (Alarms.Num() > Shown)
	{
		Text(FString::Printf(TEXT("+%d more"), Alarms.Num() - Shown), X + Pad, Y, DimColor, Font(SmallSize));
	}
}

// -------------------------------------------------------------------- selection

void AParkLinkHUD::DrawSelection(UParkLinkSubsystem* Subsystem)
{
	AParkLinkSensorBase* Selected = Subsystem->GetSelectedSensor();
	if (!Selected)
	{
		return;
	}
	const FSlateFontInfo HeadFont = Font(HeadSize, true);
	const FSlateFontInfo BodyFont = Font(BodySize);
	const float Pad = 14.f * S;

	TArray<FString> Lines;
	Selected->GetInfoText().ToString().ParseIntoArrayLines(Lines);
	if (Lines.Num() == 0)
	{
		return;
	}
	float W = 320.f * S;
	float H = Pad * 2;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FVector2D Size = Measure(Lines[Index], Index == 0 ? HeadFont : BodyFont);
		W = FMath::Max(W, Size.X + Pad * 2);
		H += Size.Y + (Index == 0 ? 8.f * S : 2.f * S);
	}
	const float X = 20.f * S;
	const float Y = Canvas->ClipY - H - 70.f * S;
	Panel(X, Y, W, H);
	DrawRect(Selected->IsInAlarm() ? BusyColor : AccentColor, X, Y, 4.f * S, H);
	float CY = Y + Pad;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const bool bHeader = Index == 0;
		const bool bAlarmLine = Lines[Index].StartsWith(TEXT("ALARM"));
		const FVector2D Size = Text(Lines[Index], X + Pad, CY, bAlarmLine ? BusyColor : (bHeader ? TextColor : DimColor), bHeader ? HeadFont : BodyFont);
		CY += Size.Y + (bHeader ? 8.f * S : 2.f * S);
	}
}

// -------------------------------------------------------------------- walk mode

void AParkLinkHUD::DrawWalkOverlay()
{
	const AParkLinkPlayerController* PC = Cast<AParkLinkPlayerController>(GetOwningPlayerController());
	const AParkLinkWalker* Walker = PC && PC->IsWalkMode() ? PC->GetWalker() : nullptr;
	if (!Walker)
	{
		return;
	}
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	AParkLinkSensorBase* Target = Walker->GetLookedAtSensor();
	const FLinearColor Cross = Target ? AccentColor : FLinearColor(1.f, 1.f, 1.f, 0.85f);
	DrawRect(Cross, CX - 11.f * S, CY - 1.f * S, 22.f * S, 2.f * S);
	DrawRect(Cross, CX - 1.f * S, CY - 11.f * S, 2.f * S, 22.f * S);

	if (Target)
	{
		const FSlateFontInfo HeadFont = Font(BodySize, true);
		const FSlateFontInfo BodyFont = Font(BodySize);
		const FSlateFontInfo SmallFont = Font(SmallSize);
		const FString Line1 = Target->DeviceId;
		const FString Line2 = Target->bHasState
			? (Target->CurrentState.Status.ToUpper() + (Target->CurrentState.Plate.IsEmpty() ? FString() : TEXT("   ") + Target->CurrentState.Plate))
			: FString(TEXT("no data"));
		const FString Line3 = TEXT("Click for details");
		const FVector2D S1 = Measure(Line1, HeadFont), S2 = Measure(Line2, BodyFont), S3 = Measure(Line3, SmallFont);
		const float Pad = 10.f * S;
		const float W = FMath::Max3(S1.X, S2.X, S3.X) + Pad * 2;
		const float H = S1.Y + S2.Y + S3.Y + Pad * 2;
		const float X = CX + 26.f * S;
		const float Y = CY + 18.f * S;
		Panel(X, Y, W, H);
		DrawRect(Target->IsInAlarm() ? BusyColor : AccentColor, X, Y, 3.f * S, H);
		Text(Line1, X + Pad, Y + Pad, TextColor, HeadFont);
		Text(Line2, X + Pad, Y + Pad + S1.Y, Target->IsInAlarm() ? BusyColor : DimColor, BodyFont);
		Text(Line3, X + Pad, Y + Pad + S1.Y + S2.Y, DimColor, SmallFont);
	}
}

void AParkLinkHUD::DrawHint()
{
	if (!bShowControlsHint)
	{
		return;
	}
	const AParkLinkPlayerController* PC = Cast<AParkLinkPlayerController>(GetOwningPlayerController());
	const bool bWalk = PC && PC->IsWalkMode();
	const FString Hint = bWalk
		? TEXT("WALK   WASD move  |  Mouse look  |  Shift run  |  Click device  |  1 / 2 floor  |  V overview")
		: TEXT("WASD pan  |  Q/E rotate  |  Right-drag orbit  |  Wheel zoom  |  Click device  |  1 / 2 floor  |  V walk inside");
	const FSlateFontInfo HintFont = Font(SmallSize);
	const FVector2D Size = Measure(Hint, HintFont);
	const float X = (Canvas->ClipX - Size.X) * 0.5f;
	const float Y = Canvas->ClipY - Size.Y - 18.f * S;
	Panel(X - 14.f * S, Y - 7.f * S, Size.X + 28.f * S, Size.Y + 14.f * S, FLinearColor(0.f, 0.f, 0.f, 0.5f));
	Text(Hint, X, Y, bWalk ? TextColor : DimColor, HintFont);
}
