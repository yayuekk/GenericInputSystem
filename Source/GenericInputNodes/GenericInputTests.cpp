#include "K2Node_GenericInput.h"
#include "GenericInput.h"
#include "Misc/AutomationTest.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "EdGraph/EdGraph.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGenericInputTest, "GenericInput.ProfileAndEvent",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FGenericInputTest::RunTest(const FString&)
{
    auto* Profile = NewObject<UGenericInputProfile>();
    Profile->InputEnum = StaticEnum<EInputActionValueType>();
    Profile->Sets.SetNum(2);
    Profile->SyncEnumRows();
    auto& Rows = Profile->Sets[0].Actions;
    if (!TestTrue(TEXT("Generated rows"), Rows.Num() >= 4)) return false;
    const int32 Count = Rows.Num();
    auto* Action = NewObject<UInputAction>();
    Rows[0].Action = Action;
    Profile->SyncEnumRows();
    TestEqual(TEXT("Second set"), Profile->Sets[1].Actions.Num(), Count);
    TestEqual(TEXT("Idempotent"), Rows.Num(), Count);
    TestTrue(TEXT("Preserve action"), Rows[0].Action == Action);

    UBlueprint* BP = FKismetEditorUtilities::CreateBlueprint(
        UGenericInputFeatureComponent::StaticClass(), GetTransientPackage(),
        MakeUniqueObjectName(GetTransientPackage(), UBlueprint::StaticClass(), TEXT("GIS_Test")),
        BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
    if (!BP || BP->UbergraphPages.IsEmpty()) return false;
    auto* Graph = BP->UbergraphPages[0].Get();
    auto* Node = NewObject<UK2Node_GenericInput>(Graph);
    Graph->AddNode(Node, false, false);
    Node->CreateNewGuid();
    Node->InputID = Rows[0].ID;
    Node->CustomFunctionName = FName(*(TEXT("GIS_Event_") + Node->InputID.ToString()));
    Node->AllocateDefaultPins();
    FKismetEditorUtilities::CompileBlueprint(BP);
    TestTrue(TEXT("Compiled"), BP->Status != BS_Error);
    auto* Handler = BP->GeneratedClass->FindFunctionByName(Node->CustomFunctionName);
    auto* Signature = UGenericInputFeatureComponent::StaticClass()->FindFunctionByName(TEXT("OnGenericInput"));
    TestTrue(TEXT("Matching event signature"), Handler && Signature && Handler->IsSignatureCompatibleWith(Signature));
    return true;
}
#endif
