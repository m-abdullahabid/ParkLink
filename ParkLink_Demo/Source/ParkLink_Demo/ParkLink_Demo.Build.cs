// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ParkLink_Demo : ModuleRules
{
	public ParkLink_Demo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		// ParkLink: live link to the bridge (WebSocket + JSON) and Project Settings page
		PrivateDependencyModuleNames.AddRange(new string[] {
			"WebSockets",
			"Json",
			"JsonUtilities",
			"DeveloperSettings",
			"SlateCore",
			"MediaAssets"
		});

		PublicIncludePaths.AddRange(new string[] {
			"ParkLink_Demo",
			"ParkLink_Demo/ParkLink",
			"ParkLink_Demo/Variant_Platforming",
			"ParkLink_Demo/Variant_Platforming/Animation",
			"ParkLink_Demo/Variant_Combat",
			"ParkLink_Demo/Variant_Combat/AI",
			"ParkLink_Demo/Variant_Combat/Animation",
			"ParkLink_Demo/Variant_Combat/Gameplay",
			"ParkLink_Demo/Variant_Combat/Interfaces",
			"ParkLink_Demo/Variant_Combat/UI",
			"ParkLink_Demo/Variant_SideScrolling",
			"ParkLink_Demo/Variant_SideScrolling/AI",
			"ParkLink_Demo/Variant_SideScrolling/Gameplay",
			"ParkLink_Demo/Variant_SideScrolling/Interfaces",
			"ParkLink_Demo/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
