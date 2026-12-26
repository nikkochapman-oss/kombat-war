using UnrealBuildTool;

/// Everything the player sees, hears and touches. What may happen in a battle is decided in KombatRules.
public class KombatWar : ModuleRules
{
	public KombatWar(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
		PrivateDependencyModuleNames.AddRange(new[] { "EnhancedInput", "InputCore", "KombatRules", "Landscape" });
	}
}
