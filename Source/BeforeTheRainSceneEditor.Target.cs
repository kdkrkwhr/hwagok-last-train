using UnrealBuildTool;

public class BeforeTheRainSceneEditorTarget : TargetRules
{
    public BeforeTheRainSceneEditorTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.Latest;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
        ExtraModuleNames.Add("BeforeTheRainScene");
    }
}
