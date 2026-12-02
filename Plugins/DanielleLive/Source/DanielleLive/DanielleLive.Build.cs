using UnrealBuildTool;
public class DanielleLive : ModuleRules
{
    public DanielleLive(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {"Core","CoreUObject","Engine","AnimGraphRuntime","InputCore","Json","Sockets","Networking"});
        if (target.bBuildEditor)
            PrivateDependencyModuleNames.AddRange(new[] {"MetaHumanPipelineCore","MetaHumanCoreTech"});
        RuntimeDependencies.Add("$(ProjectDir)/Voice/companion_voice.py", StagedFileType.NonUFS);
    }
}
