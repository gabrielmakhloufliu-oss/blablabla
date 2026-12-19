using UnrealBuildTool;

public class AyWorldEditor : ModuleRules
{
	public AyWorldEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"AyWorld"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"UnrealEd",
			"Landscape",
			"LandscapeEditor",
			"EditorSubsystem",
			"ApplicationCore"
		});
	}
}
