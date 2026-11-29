// ParkLink - Project Settings > Game > ParkLink. Stored in Config/DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "ParkLinkSettings.generated.h"

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "ParkLink"))
class PARKLINK_DEMO_API UParkLinkSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UParkLinkSettings();

	/** Bridge WebSocket endpoint. Use 127.0.0.1, not localhost (localhost may resolve to IPv6 and the bridge listens on IPv4).
	 * Use the bridge PC's IP if Unreal runs on another machine. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bridge")
	FString BridgeUrl = TEXT("ws://127.0.0.1:8765/ws");

	/** Bridge REST base URL (history, find, ...). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bridge")
	FString RestBaseUrl = TEXT("http://127.0.0.1:8765");

	/** Connect automatically when the game starts. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bridge")
	bool bAutoConnect = true;

	/** Seconds to wait before reconnecting after the connection drops. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Bridge", meta = (ClampMin = "0.5"))
	float ReconnectDelaySeconds = 2.0f;

	/** Show real CCTV video (the camera's hlsUrl from the bridge, e.g. MediaMTX) instead of the virtual
	 *  in-engine camera view. Leave off unless a stream is running (see Tools/mediamtx/README.md). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "CCTV")
	bool bUseVideoStreams = false;

	/** Log every device update (noisy). */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Debug")
	bool bVerboseLogging = false;

	static const UParkLinkSettings* Get() { return GetDefault<UParkLinkSettings>(); }
};
