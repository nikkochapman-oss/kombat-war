using UnrealBuildTool;

/// The rules of the game in plain C++. Nothing in here may include an Unreal header, except the file that registers the module:
/// the same sources are compiled and tested without Unreal in pc/tests.
public class KombatRules : ModuleRules
{
	public KombatRules(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;
		FPSemantics = FPSemanticsMode.Precise; // replays and saves must come out the same on every computer
		PrivateDependencyModuleNames.Add("Core");
	}
}
