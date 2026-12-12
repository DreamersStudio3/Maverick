// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Maverick : ModuleRules
{
	public Maverick(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.AddRange(new string[] { "Maverick/" });

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AnimGraphRuntime",
			"Json",
			"JsonUtilities",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"GameplayTags",
			"UMG",
			"Slate",
			"SlateCore",
			"CommonUI",
			"CommonInput",
			"DeveloperSettings",
			"Chooser",
			"LockOnTarget",
			"MotionWarping",
			"NavigationSystem",
        });

		PrivateDependencyModuleNames.AddRange(new string[] { "LevelSequence", "MovieScene", "GeometryCollectionEngine", "Niagara" });

		if (Target.Type == TargetRules.TargetType.Editor)
		{
			PrivateDependencyModuleNames.AddRange(new string[]
			{
				"UnrealEd",
				"AssetRegistry",
				"KismetCompiler",
				"BlueprintGraph",
				"AnimationCore",
				"MovieSceneTracks",
				"ToolMenus",
				"PropertyEditor",
				"StateTreeEditorModule",
				"PropertyBindingUtils",
				"PropertyBindingUtilsEditor",
				"Slate",
				"SlateCore"
			});
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
