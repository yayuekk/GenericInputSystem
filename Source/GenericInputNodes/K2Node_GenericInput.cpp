#include "K2Node_GenericInput.h"
#include "BlueprintActionDatabaseRegistrar.h"
#include "BlueprintNodeSpawner.h"
#include "GenericInput.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "KismetCompiler.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, GenericInputNodes)

UK2Node_GenericInput::UK2Node_GenericInput(const FObjectInitializer& Init) : Super(Init)
{
    bOverrideFunction = false;
    EventReference.SetExternalMember(TEXT("OnGenericInput"), UGenericInputFeatureComponent::StaticClass());
    CustomFunctionName = TEXT("GIS_Event_None");
}

TArray<FString> UK2Node_GenericInput::GetInputIDs() const
{
    UBlueprint* BP = GetGraph() ? FBlueprintEditorUtils::FindBlueprintForGraph(GetGraph()) : nullptr;
    const auto* CDO = BP && BP->GeneratedClass ?
        Cast<UGenericInputFeatureComponent>(BP->GeneratedClass->GetDefaultObject()) : nullptr;
    return CDO && CDO->InputProfile ? CDO->InputProfile->InputNames() : TArray<FString>();
}

void UK2Node_GenericInput::PostEditChangeProperty(FPropertyChangedEvent& Change)
{
    CustomFunctionName = FName(*(TEXT("GIS_Event_") + InputID.ToString()));
    Super::PostEditChangeProperty(Change);
    if (GetGraph()) FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(GetBlueprint());
}

void UK2Node_GenericInput::GetMenuActions(FBlueprintActionDatabaseRegistrar& Registrar) const
{
    if (Registrar.IsOpenForRegistration(GetClass()))
        Registrar.AddBlueprintAction(GetClass(), UBlueprintNodeSpawner::Create(GetClass()));
}

FText UK2Node_GenericInput::GetNodeTitle(ENodeTitleType::Type Type) const
{
    return FText::FromString(InputID.IsNone() ? TEXT("Generic Input Event") :
        TEXT("Generic Input Event - ") + InputID.ToString());
}

FText UK2Node_GenericInput::GetMenuCategory() const
{
    return FText::FromString(TEXT("Generic Input"));
}

bool UK2Node_GenericInput::IsCompatibleWithGraph(const UEdGraph* Graph) const
{
    const auto* BP = FBlueprintEditorUtils::FindBlueprintForGraph(Graph);
    return BP && BP->ParentClass && BP->ParentClass->IsChildOf(UGenericInputFeatureComponent::StaticClass())
        && Super::IsCompatibleWithGraph(Graph);
}

void UK2Node_GenericInput::ValidateNodeDuringCompilation(FCompilerResultsLog& Log) const
{
    Super::ValidateNodeDuringCompilation(Log);
    if (InputID.IsNone()) Log.Error(TEXT("Select an Input ID on @@"), this);
}
