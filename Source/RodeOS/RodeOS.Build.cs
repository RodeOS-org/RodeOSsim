using UnrealBuildTool;

public class RodeOS : ModuleRules
{
    public RodeOS(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(
            new string[]
            {
                "Core",
                "CoreUObject",
                "Engine",
                "InputCore",
                "HTTP",
                "WebSockets",
                "Json",
                "JsonUtilities"
            }
        );

        PrivateDependencyModuleNames.AddRange(
            new string[]
            {
                "ImageCore",
                "ImageWrapper",
                "RenderCore",
                "RHI"
            }
        );
    }
}