// ParkLink - the smaller device actors.

#include "ParkLinkDevices.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "MediaPlayer.h"
#include "MediaTexture.h"
#include "ParkLinkLog.h"
#include "ParkLinkSettings.h"

namespace
{
	const TCHAR* CubePath = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* CylinderPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");

	UStaticMeshComponent* MakeMesh(AActor* Owner, USceneComponent* Parent, const FName Name, UStaticMesh* Mesh,
		const FVector& Location, const FVector& Scale, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Comp = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Comp->SetupAttachment(Parent);
		Comp->SetStaticMesh(Mesh);
		Comp->SetRelativeLocation(Location);
		Comp->SetRelativeRotation(Rotation);
		Comp->SetRelativeScale3D(Scale);
		Comp->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		return Comp;
	}

	const FLinearColor DeviceGrey(0.12f, 0.13f, 0.15f);
}

// ===================================================================== CO sensor

AParkLinkCOSensor::AParkLinkCOSensor()
{
	// Placed at ceiling height; the body hangs from the actor origin.
	Body = MakeMesh(this, Root, TEXT("Body"), LoadEngineMesh(CylinderPath), FVector(0.f, 0.f, -15.f), FVector(0.35f, 0.35f, 0.3f));
	StatusLamp->SetRelativeLocation(FVector(0.f, 0.f, -40.f));
	Label->SetRelativeLocation(FVector(0.f, 0.f, 20.f));
	StatusLightIntensity = 2000.f;
}

FString AParkLinkCOSensor::GetLabelText() const
{
	return bHasState ? FString::Printf(TEXT("%s\n%.0f ppm"), *DeviceId, CurrentState.Ppm) : DeviceId;
}

void AParkLinkCOSensor::RefreshVisuals()
{
	Super::RefreshVisuals();
	SetMeshColor(Body, FLinearColor(0.8f, 0.8f, 0.82f));
}

// ========================================================================== CCTV

AParkLinkCCTV::AParkLinkCCTV()
{
	UStaticMesh* Cube = LoadEngineMesh(CubePath);
	Body = MakeMesh(this, Root, TEXT("Body"), Cube, FVector(0.f, 0.f, 0.f), FVector(0.25f, 0.5f, 0.22f));
	Lens = MakeMesh(this, Root, TEXT("Lens"), LoadEngineMesh(CylinderPath), FVector(0.f, 30.f, 0.f), FVector(0.15f, 0.15f, 0.1f), FRotator(0.f, 0.f, 90.f));
	StatusLamp->SetRelativeLocation(FVector(0.f, -20.f, 18.f));
	StatusLamp->SetRelativeScale3D(FVector(0.08f));
	StatusLightIntensity = 300.f;
	Label->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	Label->SetWorldSize(30.f);

	// Virtual CCTV: the body looks along local +Y, tilted down at the floor.
	FeedCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("FeedCapture"));
	FeedCapture->SetupAttachment(Root);
	FeedCapture->SetRelativeLocation(FVector(0.f, 40.f, -5.f));
	FeedCapture->SetRelativeRotation(FRotator(-28.f, 90.f, 0.f));
	FeedCapture->bCaptureEveryFrame = false;
	FeedCapture->bCaptureOnMovement = false;
	FeedCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	FeedCapture->FOVAngle = FeedFieldOfView;
	FeedCapture->SetAutoActivate(false);
	// CCTV look: washed-out colour, grain, vignette.
	FPostProcessSettings& PP = FeedCapture->PostProcessSettings;
	PP.bOverride_ColorSaturation = true;
	PP.ColorSaturation = FVector4(0.35f, 0.35f, 0.35f, 1.f);
	PP.bOverride_ColorContrast = true;
	PP.ColorContrast = FVector4(1.15f, 1.15f, 1.15f, 1.f);
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = 0.45f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.7f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 1.5f;
	FeedCapture->PostProcessBlendWeight = 1.f;
}

void AParkLinkCCTV::StartFeed(bool bAimAtTarget, FVector Target)
{
	bFeedActive = true;

	// Real stream (MediaMTX HLS) when enabled in Project Settings > ParkLink.
	const FString Url = GetHlsUrl();
	if (UParkLinkSettings::Get()->bUseVideoStreams && !Url.IsEmpty())
	{
		if (!FeedPlayer)
		{
			FeedPlayer = NewObject<UMediaPlayer>(this);
			FeedPlayer->SetLooping(true);
			FeedMediaTexture = NewObject<UMediaTexture>(this);
			FeedMediaTexture->AutoClear = true;
			FeedMediaTexture->SetMediaPlayer(FeedPlayer);
			FeedMediaTexture->UpdateResource();
		}
		bShowingStream = FeedPlayer->OpenUrl(Url);
		UE_LOG(LogParkLink, Log, TEXT("%s: opening stream %s (%s)"), *DeviceId, *Url, bShowingStream ? TEXT("ok") : TEXT("failed, using virtual feed"));
		if (bShowingStream)
		{
			return;
		}
	}

	// Virtual feed: render the twin from this camera.
	bShowingStream = false;
	if (!FeedTarget)
	{
		FeedTarget = NewObject<UTextureRenderTarget2D>(this);
		FeedTarget->RenderTargetFormat = ETextureRenderTargetFormat::RTF_RGBA8;
		FeedTarget->InitAutoFormat(FeedResolution.X, FeedResolution.Y);
		FeedTarget->UpdateResourceImmediate(true);
	}
	FeedCapture->TextureTarget = FeedTarget;
	FeedCapture->FOVAngle = FeedFieldOfView;
	if (bAimAtTarget)
	{
		// "PTZ": turn towards the incident.
		FeedCapture->SetWorldRotation((Target - FeedCapture->GetComponentLocation()).Rotation());
	}
	else
	{
		FeedCapture->SetRelativeRotation(FRotator(-28.f, 90.f, 0.f));
	}
	FeedCapture->bCaptureEveryFrame = true;
	FeedCapture->Activate(true);
}

void AParkLinkCCTV::StopFeed()
{
	bFeedActive = false;
	if (FeedCapture)
	{
		FeedCapture->bCaptureEveryFrame = false;
		FeedCapture->Deactivate();
	}
	if (FeedPlayer)
	{
		FeedPlayer->Close();
	}
	bShowingStream = false;
}

UTexture* AParkLinkCCTV::GetFeedTexture() const
{
	if (bShowingStream && FeedMediaTexture)
	{
		return FeedMediaTexture;
	}
	return FeedTarget;
}

void AParkLinkCCTV::RefreshVisuals()
{
	Super::RefreshVisuals();
	SetMeshColor(Body, FLinearColor(0.85f, 0.85f, 0.87f));
	SetMeshColor(Lens, DeviceGrey);
	StatusLamp->SetRelativeScale3D(FVector(0.08f)); // base resets the lamp scale
}

// ================================================================== panic button

AParkLinkPanicButton::AParkLinkPanicButton()
{
	UStaticMesh* Cube = LoadEngineMesh(CubePath);
	Post = MakeMesh(this, Root, TEXT("Post"), Cube, FVector(0.f, 0.f, 60.f), FVector(0.15f, 0.15f, 1.2f));
	Box = MakeMesh(this, Root, TEXT("Box"), Cube, FVector(0.f, 0.f, 130.f), FVector(0.35f, 0.2f, 0.35f));
	StatusLamp->SetRelativeLocation(FVector(0.f, 0.f, 175.f));
	Label->SetRelativeLocation(FVector(0.f, 0.f, 200.f));
	StatusLightIntensity = 1500.f;
}

void AParkLinkPanicButton::RefreshVisuals()
{
	Super::RefreshVisuals();
	SetMeshColor(Post, FLinearColor(0.9f, 0.75f, 0.05f));
	SetMeshColor(Box, IsInAlarm() || CurrentState.IsAlarm() ? AlarmColor : FLinearColor(0.5f, 0.03f, 0.03f));
}

// ================================================================== barrier gate

AParkLinkBarrierGate::AParkLinkBarrierGate()
{
	UStaticMesh* Cube = LoadEngineMesh(CubePath);
	Housing = MakeMesh(this, Root, TEXT("Housing"), Cube, FVector(0.f, 0.f, 55.f), FVector(0.4f, 0.4f, 1.1f));

	ArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmPivot"));
	ArmPivot->SetupAttachment(Root);
	ArmPivot->SetRelativeLocation(FVector(0.f, 0.f, 95.f));

	Arm = MakeMesh(this, ArmPivot, TEXT("Arm"), Cube, FVector::ZeroVector, FVector(1.f, 0.1f, 0.1f));

	StatusLamp->SetRelativeLocation(FVector(0.f, 0.f, 125.f));
	Label->SetRelativeLocation(FVector(0.f, 0.f, 150.f));
	StatusLightIntensity = 1000.f;
}

void AParkLinkBarrierGate::OnConstruction(const FTransform& Transform)
{
	// Arm extends along +X from the hinge; the engine cube is 100 cm.
	Arm->SetRelativeScale3D(FVector(ArmLength / 100.f, 0.1f, 0.1f));
	Arm->SetRelativeLocation(FVector(ArmLength * 0.5f, 0.f, 0.f));
	Super::OnConstruction(Transform);
}

FString AParkLinkBarrierGate::GetLabelText() const
{
	return bHasState ? FString::Printf(TEXT("%s\n%s"), *DeviceId, *CurrentState.GetValue(TEXT("state")).ToUpper()) : DeviceId;
}

void AParkLinkBarrierGate::RefreshVisuals()
{
	Super::RefreshVisuals();
	SetMeshColor(Housing, FLinearColor(0.9f, 0.75f, 0.05f));
	SetMeshColor(Arm, FLinearColor(0.9f, 0.9f, 0.9f));

	ArmTarget = IsOpen() ? OpenAngle : 0.f;
	if (!HasActorBegunPlay())
	{
		ArmAngle = ArmTarget;
		ArmPivot->SetRelativeRotation(FRotator(ArmAngle, 0.f, 0.f));
	}
	UpdateTickEnabled();
}

bool AParkLinkBarrierGate::NeedsTick() const
{
	return Super::NeedsTick() || !FMath::IsNearlyEqual(ArmAngle, ArmTarget);
}

void AParkLinkBarrierGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ArmAngle = FMath::FInterpConstantTo(ArmAngle, ArmTarget, DeltaSeconds, ArmSpeed);
	ArmPivot->SetRelativeRotation(FRotator(ArmAngle, 0.f, 0.f)); // pitch up around the hinge
}

// ==================================================================== LPR camera

AParkLinkLPRCamera::AParkLinkLPRCamera()
{
	UStaticMesh* Cube = LoadEngineMesh(CubePath);
	Pole = MakeMesh(this, Root, TEXT("Pole"), LoadEngineMesh(CylinderPath), FVector(0.f, 0.f, 120.f), FVector(0.1f, 0.1f, 2.4f));
	Body = MakeMesh(this, Root, TEXT("Body"), Cube, FVector(0.f, 15.f, 245.f), FVector(0.25f, 0.45f, 0.22f));
	StatusLamp->SetRelativeLocation(FVector(0.f, 40.f, 245.f));
	StatusLamp->SetRelativeScale3D(FVector(0.1f));
	Label->SetRelativeLocation(FVector(0.f, 0.f, 280.f));
	Label->SetWorldSize(50.f);
	StatusLightIntensity = 500.f;
}

FString AParkLinkLPRCamera::GetLabelText() const
{
	const FString Plate = GetLastPlate();
	return Plate.IsEmpty() ? DeviceId : FString::Printf(TEXT("%s\n%s (%s)"), *DeviceId, *Plate, *GetLastDirection().ToUpper());
}

void AParkLinkLPRCamera::RefreshVisuals()
{
	Super::RefreshVisuals();
	SetMeshColor(Pole, DeviceGrey);
	SetMeshColor(Body, FLinearColor(0.85f, 0.85f, 0.87f));

	// New plate read -> flash.
	const FString ReadAt = CurrentState.GetValue(TEXT("readAt"));
	if (!ReadAt.IsEmpty() && ReadAt != LastReadAt)
	{
		const bool bFirst = LastReadAt.IsEmpty();
		LastReadAt = ReadAt;
		if (!bFirst && HasActorBegunPlay())
		{
			FlashRemaining = FlashSeconds;
		}
	}
	StatusLamp->SetRelativeScale3D(FVector(0.1f));
	UpdateTickEnabled();
}

bool AParkLinkLPRCamera::NeedsTick() const
{
	return Super::NeedsTick() || FlashRemaining > 0.f;
}

void AParkLinkLPRCamera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (FlashRemaining > 0.f)
	{
		FlashRemaining -= DeltaSeconds;
		const bool bOn = FlashRemaining > 0.f && FMath::Fmod(FlashRemaining, 0.2f) > 0.1f;
		StatusLight->SetLightColor(bOn ? FLinearColor::White : CurrentStatusColor);
		StatusLight->SetIntensity(bOn ? 20000.f : StatusLightIntensity);
		StatusLight->SetAttenuationRadius(bOn ? 800.f : 300.f);
	}
}
