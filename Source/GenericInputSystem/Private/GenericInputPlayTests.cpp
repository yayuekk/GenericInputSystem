#include "GenericInputStateTreeComponent.h"
#include "GenericInput.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGenericInputPlayTest, "GenericInput.StrategyPlay",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FGenericInputPlayTest::RunTest(const FString&)
{
    using EMode = EGenericInputMode;
    using FTree = UGenericInputStateTreeComponent;
    APlayerController* PC = nullptr;
    for (const auto& Context : GEngine->GetWorldContexts())
        if (Context.World() && Context.World()->IsGameWorld())
            PC = Context.World()->GetFirstPlayerController();
    if (!TestNotNull(TEXT("Local controller"), PC)) return false;
    auto* Tree = PC->FindComponentByClass<FTree>();
    auto* Router = PC->FindComponentByClass<UGenericInputRouterComponent>();
    if (!TestTrue(TEXT("Local tree auto-started"), Tree && Router && Tree->IsRunning())) return false;
    auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
    if (!TestNotNull(TEXT("Enhanced input"), Subsystem)) return false;
    auto* Map = NewObject<UInputMappingContext>();
    auto AddFeature = [PC, Map](EMode Mode)
    {
        auto* Feature = NewObject<UGenericInputFeatureComponent>(PC);
        auto* Profile = NewObject<UGenericInputProfile>(Feature);
        Profile->Group = FTree::GroupTag(Mode);
        auto& Set = Profile->Sets.AddDefaulted_GetRef();
        Set.Maps.AddDefaulted_GetRef().Context = Map;
        Profile->InputEnum = StaticEnum<EInputActionValueType>();
        auto& Row = Set.Actions.AddDefaulted_GetRef();
        Row.ID = FName(*Profile->InputNames()[0]);
        Row.Action = NewObject<UInputAction>(Profile);
        Feature->InputProfile = Profile;
        Feature->RegisterComponent();
        return Feature;
    };
    auto Tick = [Tree]() { Tree->TickComponent(0.016f, LEVELTICK_All, &Tree->PrimaryComponentTick); };
    auto* Normal = AddFeature(EMode::Normal);
    auto* Build = AddFeature(EMode::Building);
    auto* Second = AddFeature(EMode::Building);
    auto* Aim = AddFeature(EMode::Targeting);
    TestTrue(TEXT("Default gates"), Normal->IsInputActive() && !Build->IsInputActive());
    for (int32 Cycle = 0; Cycle < 10; ++Cycle)
    {
        TestTrue(TEXT("Request building"), Tree->RequestInputMode(EMode::Building));
        Tick();
        TestTrue(TEXT("Building only"), !Normal->IsInputActive() && Build->IsInputActive() && !Aim->IsInputActive());
        TestTrue(TEXT("Switch to targeting"), Tree->RequestInputMode(EMode::Targeting));
        Tick();
        TestTrue(TEXT("Targeting only"), Aim->IsInputActive() && !Build->IsInputActive());
        Tree->CancelInputMode();
        Tick();
        TestTrue(TEXT("Cancel restores normal"), Normal->IsInputActive() && !Aim->IsInputActive());
    }
    Tree->RequestInputMode(EMode::Building);
    Tick();
    Build->DestroyComponent();
    Tick();
    TestTrue(TEXT("One provider remains"), Second->IsInputActive() && Subsystem->HasMappingContext(Map));
    Second->DestroyComponent();
    Tick();
    TestTrue(TEXT("Last removal restores selection"), Normal->IsInputActive());
    Aim->DestroyComponent();
    Normal->DestroyComponent();
    TestFalse(TEXT("No mapping leak"), Subsystem->HasMappingContext(Map));
    return true;
}
#endif
