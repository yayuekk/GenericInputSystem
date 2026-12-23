#pragma once
#include "Components/StateTreeComponent.h"
#include "StateTreeTaskBase.h"
#include "GenericInputStateTreeComponent.generated.h"

UENUM(BlueprintType)
enum class EGenericInputMode : uint8
{
    Normal, Building, Targeting, Formation, UI
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FGenericModeChanged, EGenericInputMode, Previous, EGenericInputMode, Current);

UCLASS(ClassGroup=Input, meta=(BlueprintSpawnableComponent))
class GENERICINPUTSYSTEM_API UGenericInputStateTreeComponent : public UStateTreeComponent
{
    GENERATED_BODY()
public:
    UGenericInputStateTreeComponent();
    UPROPERTY(EditDefaultsOnly, Category="Generic Input")
    TSoftObjectPtr<UStateTree> DefaultInputTree;
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;

    UPROPERTY(BlueprintAssignable, Category="Generic Input")
    FGenericModeChanged OnModeChanged;

    UFUNCTION(BlueprintPure, Category="Generic Input")
    EGenericInputMode GetInputMode() const { return Current; }

    UFUNCTION(BlueprintCallable, Category="Generic Input")
    bool RequestInputMode(EGenericInputMode Mode);

    UFUNCTION(BlueprintCallable, Category="Generic Input")
    bool CancelInputMode() { return RequestInputMode(EGenericInputMode::Normal); }

    UFUNCTION(BlueprintPure, Category="Generic Input")
    bool CanEnterMode(EGenericInputMode Mode) const;

    static FGameplayTag EventTag(EGenericInputMode Mode);
    static FGameplayTag GroupTag(EGenericInputMode Mode);
    static bool IsManagedGroup(FGameplayTag Group);
    void CheckProviders();
private:
    friend struct FGenericModeTask;
    void EnterMode(EGenericInputMode Mode);
    EGenericInputMode Current = EGenericInputMode::Normal;
    TOptional<EGenericInputMode> Pending;
    bool bClosing = false;
};

USTRUCT()
struct GENERICINPUTSYSTEM_API FGenericModeData
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category=Parameter)
    EGenericInputMode Mode = EGenericInputMode::Normal;
    UPROPERTY(Transient)
    TWeakObjectPtr<class UGenericInputRouterComponent> Router;
    UPROPERTY(Transient)
    TArray<FGameplayTag> Held;
};

USTRUCT(meta=(DisplayName="Enter Generic Input Mode", Category="Input"))
struct GENERICINPUTSYSTEM_API FGenericModeTask : public FStateTreeTaskCommonBase
{
    GENERATED_BODY()
    using FInstanceDataType = FGenericModeData;
    virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
    virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
        const FStateTreeTransitionResult& Transition) const override;
    virtual void ExitState(FStateTreeExecutionContext& Context,
        const FStateTreeTransitionResult& Transition) const override;
};

