// Copyright Eagle 3D Streaming, All Rights Reserved.

using UnrealBuildTool;

// [E3DS-PS2-BRIDGE] No compile-time dependency on Pixel Streaming 1 or 2.
// The plugin talks to whichever Pixel Streaming plugin the project enabled, through reflection
// (see E3DSPixelStreamingBridge.cpp), so the same binary works with PS1 or PS2.
public class E3DSFeatures : ModuleRules
{
	public E3DSFeatures(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrecompileForTargets = PrecompileTargetsType.Any;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Json", "Projects" });
	}
}
