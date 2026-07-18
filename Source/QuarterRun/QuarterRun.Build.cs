using UnrealBuildTool;

public class QuarterRun : ModuleRules
{
	public QuarterRun(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UMG"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"InputCore",
			"EnhancedInput",
			"Slate",
			"SlateCore",
			"AudioMixer",
			"DeveloperSettings",
			"Projects",
			"Json",
			"JsonUtilities",
			"RenderCore"
		});
	}
}
