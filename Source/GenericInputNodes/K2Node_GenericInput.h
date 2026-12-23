#pragma once
#include "K2Node_Event.h"
#include "K2Node_GenericInput.generated.h"

UCLASS()
class UK2Node_GenericInput : public UK2Node_Event
{
    GENERATED_BODY()
public:
    UK2Node_GenericInput(const FObjectInitializer& Init);
    UPROPERTY(EditAnywhere, Category="Input", meta=(GetOptions="GetInputIDs"))
    FName InputID;
    UFUNCTION()
    TArray<FString> GetInputIDs() const;
    virtual void PostEditChangeProperty(FPropertyChangedEvent& Change) override;
    virtual void GetMenuActions(FBlueprintActionDatabaseRegistrar& Registrar) const override;
    virtual FText GetNodeTitle(ENodeTitleType::Type Type) const override;
    virtual FText GetMenuCategory() const override;
    virtual bool IsCompatibleWithGraph(const UEdGraph* Graph) const override;
    virtual void ValidateNodeDuringCompilation(FCompilerResultsLog& Log) const override;
};
