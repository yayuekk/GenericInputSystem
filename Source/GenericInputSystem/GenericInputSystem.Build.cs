using UnrealBuildTool;

public class GenericInputSystem : ModuleRules
{
    public GenericInputSystem(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "EnhancedInput", "GameplayTags", "StateTreeModule", "GameplayStateTreeModule", "AIModule"
        });
        PrivateDependencyModuleNames.Add("ModularGameplay");
    }
}

