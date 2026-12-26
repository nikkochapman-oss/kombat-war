using UnrealBuildTool;

public class KombatWarEditorTarget : TargetRules
{
	public KombatWarEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new[] { "KombatRules", "KombatWar" });
	}
}
