using UnrealBuildTool;
using System.Collections.Generic;

public class LudingBridge1935EditorTarget : TargetRules
{
	public LudingBridge1935EditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.Add("LudingBridge1935");
	}
}
