// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Proyavka : ModuleRules
{
	public Proyavka(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// UMG/Slate нужны базовым классам виджетов и CreateWidget/AddToViewport.
		// EnhancedInput — биндингам IA_* в C++.
		// Kismet/KismetMaterialLibrary.h живёт в модуле Engine, поэтому для MPC
		// отдельный модуль не требуется.
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"UMG",
			"Slate",
			"SlateCore"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });
	}
}
