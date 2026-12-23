#pragma once
#include "CoreMinimal.h"
#include "GenericInput.h"
#include "StateTreeTaskBase.h"
#include "GenericInputGroupTask.generated.h"

USTRUCT()
struct GENERICINPUTSYSTEM_API FGenericInputGroupData
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category=Input)
    TObjectPtr<AActor> Controller;
    UPROPERTY(EditAnywhere, Category=Parameter)
    FGameplayTag Group;
    UPROPERTY(Transient)
    TWeakObjectPtr<UGenericInputRouterComponent> Router;
    UPROPERTY(Transient)
    FGameplayTag Held;
};

USTRUCT(meta=(DisplayName="Activate Generic Input Group", Category="Input"))
struct GENERICINPUTSYSTEM_API FGenericInputGroupTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()
    using FInstanceDataType = FGenericInputGroupData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
        const FStateTreeTransitionResult& Transition) const override;
    virtual void ExitState(FStateTreeExecutionContext& Context,
        const FStateTreeTransitionResult& Transition) const override;
};
