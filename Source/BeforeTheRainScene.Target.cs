using UnrealBuildTool;

public class BeforeTheRainSceneTarget : TargetRules
{
    public BeforeTheRainSceneTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("BeforeTheRainScene");
    }
}
