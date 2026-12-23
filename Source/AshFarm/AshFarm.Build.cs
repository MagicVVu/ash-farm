// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class AshFarm : ModuleRules
{
	public AshFarm(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"AIModule",
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"Niagara",
			"CommonUI",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new[] { "SlateCore", "MeshDescription", "StaticMeshDescription", "HeadMountedDisplay", "XRBase" });
		RuntimeDependencies.Add("$(ProjectDir)/Content/0_/Glazing/Windows.bin", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/0_/Glazing/Storeys.bin", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/0_/Glazing/Supplies.bin", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/0_/Glazing/Furniture.bin", StagedFileType.UFS);
		if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "ImageCore", "UMGEditor", "UnrealEd", "KismetCompiler" });

		PublicIncludePaths.AddRange(new string[] {
			"AshFarm",
			"AshFarm/Variant_Strategy",
			"AshFarm/Variant_Strategy/UI",
			"AshFarm/Variant_TwinStick",
			"AshFarm/Variant_TwinStick/AI",
			"AshFarm/Variant_TwinStick/Gameplay",
			"AshFarm/Variant_TwinStick/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
