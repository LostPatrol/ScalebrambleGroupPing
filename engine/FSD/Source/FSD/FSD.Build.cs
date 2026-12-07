// Compile the editor commandlet and its stock type declarations.
using UnrealBuildTool;

public class FSD : ModuleRules
{
    // Keep the generator's dependencies confined to the editor project.
    public FSD(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "UnrealEd", "BlueprintGraph", "KismetCompiler", "AssetRegistry"
        });
    }
}
