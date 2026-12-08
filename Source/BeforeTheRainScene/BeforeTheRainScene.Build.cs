using UnrealBuildTool;

public class BeforeTheRainScene : ModuleRules
{
    public BeforeTheRainScene(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "UMG", "AIModule" });
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI" });
        if (Target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "UMGEditor", "AnimGraph", "BlueprintGraph", "MeshDescription", "StaticMeshDescription", "SkeletalMeshDescription" });
        PrivateDependencyModuleNames.AddRange(new[] { "CinematicCamera", "EngineCameras", "NavigationSystem", "Slate", "SlateCore", "InputCore", "AnimGraphRuntime", "HairStrandsCore" });
    }
}
