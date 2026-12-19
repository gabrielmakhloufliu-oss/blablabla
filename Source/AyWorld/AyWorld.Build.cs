using UnrealBuildTool;

public class AyWorld : ModuleRules
{
	public AyWorld(ReadOnlyTargetRules Target) : base(Target)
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
			"Slate",
			"SlateCore",
			"Landscape",
			"CableComponent",
			"GeometryCore",
			"GeometryFramework",
			"Water",
			"MediaAssets"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"AyWorld",
			"AyWorld/UI",
			"AyWorld/Chop",
			"AyWorld/Build",
			"AyWorld/Wildlife",
			"AyWorld/Riding",
			"AyWorld/Dialogue",
			"AyWorld/Disaster",
			"AyWorld/Variant_Horror",
			"AyWorld/Variant_Horror/UI",
			"AyWorld/Variant_Shooter",
			"AyWorld/Variant_Shooter/AI",
			"AyWorld/Variant_Shooter/UI",
			"AyWorld/Variant_Shooter/Weapons"
		});

	}
}
