using UnrealBuildTool;

public class LudingBridge1935 : ModuleRules
{
	public LudingBridge1935(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"Slate",
			"SlateCore",
			"UMG",
			"RenderCore",
			"Niagara",
			"HeadMountedDisplay", "EnhancedInput", "XRBase"
		});
	}
}
