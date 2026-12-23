#include "GenericInputStateTreeComponent.h"
#include "GenericInput.h"
#include "Components/StateTreeComponentSchema.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeCompiler.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeState.h"
#include "Misc/AutomationTest.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#include "Editor.h"
#include "Engine/World.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGenericModeTest, "GenericInput.ModeTree",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGenericModeTest::RunTest(const FString&)
{
    using EMode = EGenericInputMode;
    using FTree = UGenericInputStateTreeComponent;
    const FString Path = TEXT("/GenericInputSystem/ST_PlayerInput");
    UStateTree* Tree = nullptr;
    if (FPackageName::DoesPackageExist(Path))
    {
        Tree = LoadObject<UStateTree>(nullptr, TEXT("/GenericInputSystem/ST_PlayerInput.ST_PlayerInput"));
    }
    else if (FParse::Param(FCommandLine::Get(), TEXT("CreateGenericInputTree")))
    {
        UPackage* Package = CreatePackage(*Path);
        Tree = NewObject<UStateTree>(Package, TEXT("ST_PlayerInput"), RF_Public | RF_Standalone | RF_Transactional);
        auto* Data = NewObject<UStateTreeEditorData>(Tree, NAME_None, RF_Transactional);
        Tree->EditorData = Data;
        Data->Schema = NewObject<UStateTreeComponentSchema>(Data);
        auto& Root = Data->AddRootState();
        TArray<UStateTreeState*> States;
        for (int32 Index = 0; Index < 5; ++Index)
        {
            const EMode Mode = EMode(Index);
            auto& State = Root.AddChildState(FName(*StaticEnum<EMode>()->GetNameStringByValue(Index)));
            State.AddTask<FGenericModeTask>().GetInstanceData().Mode = Mode;
            States.Add(&State);
        }
        for (auto* State : States)
            for (int32 Index = 0; Index < States.Num(); ++Index)
                if (States[Index] != State)
                    State->AddTransition(EStateTreeTransitionTrigger::OnEvent, FTree::EventTag(EMode(Index)),
                        EStateTreeTransitionType::GotoState, States[Index]);
        FStateTreeCompilerLog Log;
        FStateTreeCompiler Compiler(Log);
        if (!Compiler.Compile(*Tree))
        {
            Log.DumpToLog(Tree, LogTemp);
            return false;
        }
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
        if (!UPackage::SavePackage(Package, Tree, *File, Args)) return false;
    }
    if (!TestNotNull(TEXT("Load ST_PlayerInput"), Tree)) return false;
    auto* World = GEditor->GetEditorWorldContext().World();
    AActor* Owner = World->SpawnActor<AActor>();
    auto* Router = NewObject<UGenericInputRouterComponent>(Owner);
    Router->RegisterComponent();
    auto* Component = NewObject<FTree>(Owner);
    Component->RegisterComponent();
    Component->SetStateTree(Tree);
    Component->StartLogic();
    TestTrue(TEXT("Running"), Component->IsRunning());
    TestTrue(TEXT("Default selection"), Router->IsGroupActive(FTree::GroupTag(EMode::Normal)));
    TestFalse(TEXT("No building provider"), Component->RequestInputMode(EMode::Building));
    for (int32 Index = 1; Index < 5; ++Index)
    {
        const EMode Mode = EMode(Index);
        Component->SendStateTreeEvent(FTree::EventTag(Mode));
        Component->TickComponent(0.016f, LEVELTICK_All, &Component->PrimaryComponentTick);
        TestTrue(TEXT("Exclusive group"), Router->IsGroupActive(FTree::GroupTag(Mode))
            && !Router->IsGroupActive(FTree::GroupTag(EMode::Normal)));
        Component->TickComponent(0.016f, LEVELTICK_All, &Component->PrimaryComponentTick);
        TestTrue(TEXT("Missing provider falls back"), Component->GetInputMode() == EMode::Normal);
    }
    auto* Provider = NewObject<UGenericInputFeatureComponent>(Owner);
    Provider->InputProfile = NewObject<UGenericInputProfile>(Provider);
    Provider->InputProfile->Group = FTree::GroupTag(EMode::Building);
    Provider->RegisterComponent();
    Provider->RegisterAllComponentTickFunctions(true);
    Provider->BeginPlay();
    TestTrue(TEXT("Registered feature available"), Component->RequestInputMode(EMode::Building));
    Component->TickComponent(0.016f, LEVELTICK_All, &Component->PrimaryComponentTick);
    TestTrue(TEXT("Building activated"), Component->GetInputMode() == EMode::Building);
    Provider->DestroyComponent();
    Component->TickComponent(0.016f, LEVELTICK_All, &Component->PrimaryComponentTick);
    TestTrue(TEXT("Unload restored normal"), Component->GetInputMode() == EMode::Normal);
    Component->StopLogic(TEXT("Test"));
    TestFalse(TEXT("Released on stop"), Router->IsGroupActive(FTree::GroupTag(EMode::Normal)));
    Owner->Destroy();
    return true;
}
#endif

