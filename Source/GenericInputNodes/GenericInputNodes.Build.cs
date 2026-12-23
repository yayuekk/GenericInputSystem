using UnrealBuildTool;

public class GenericInputNodes : ModuleRules
{
    public GenericInputNodes(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        PrivateDependencyModuleNames.AddRange(new[] {
            "EnhancedInput", "Core", "CoreUObject", "Engine", "BlueprintGraph", "UnrealEd",
            "PropertyBindingUtils", "StateTreeEditorModule", "GameplayTags", "StateTreeModule", "GameplayStateTreeModule", "KismetCompiler", "GenericInputSystem"
        });
    }
}



