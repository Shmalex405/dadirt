using UnrealBuildTool;

public class DaDirt : ModuleRules
{
	public DaDirt(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// The module folder is an include root, so the bike library's
		// "Bike/<Area>/..." includes resolve from any subfolder (the same root
		// Tools/BikeBench/bench.py uses outside the editor).
		PrivateIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"Niagara",
			"ProceduralMeshComponent",
			"DaDirtShaders"
		});

		// Render-graph / compute-shader plumbing for the dirt simulation.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"RenderCore",
			"RHI",
			"Projects"
		});
	}
}
