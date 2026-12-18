using UnrealBuildTool;
using System.Collections.Generic;

public class LudingBridge1935Target : TargetRules
{
	public LudingBridge1935Target(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("LudingBridge1935");
	}
}
