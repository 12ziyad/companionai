using UnrealBuildTool;
public class DanielleRigTools : ModuleRules
{
    public DanielleRigTools(ReadOnlyTargetRules Target) : base(Target)
    {
        PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","UnrealEd","BlueprintGraph","AnimGraph","AnimGraphRuntime","KismetCompiler"});
    }
}
