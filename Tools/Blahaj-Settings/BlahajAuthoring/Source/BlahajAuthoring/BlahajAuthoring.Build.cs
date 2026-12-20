using UnrealBuildTool;

public class BlahajAuthoring : ModuleRules
{
    public BlahajAuthoring(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph",
            "Kismet", "AssetRegistry", "MeshDescription", "StaticMeshDescription",
            "UMG", "UMGEditor", "Slate", "SlateCore", "InputCore", "MaterialEditor"
        });
    }
}
