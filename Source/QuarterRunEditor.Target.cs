using UnrealBuildTool;
using System.Collections.Generic;

public class QuarterRunEditorTarget : TargetRules
{
	public QuarterRunEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("QuarterRun");
	}
}
