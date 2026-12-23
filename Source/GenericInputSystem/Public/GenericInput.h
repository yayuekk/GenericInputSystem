#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "InputAction.h"
#include "GenericInput.generated.h"

class UEnhancedInputComponent;
class UEnhancedInputLocalPlayerSubsystem;
class UInputMappingContext;
class UGenericInputFeatureComponent;

USTRUCT(BlueprintType)
struct GENERICINPUTSYSTEM_API FGenericInputEvent
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly, Category="Input")
    FName ID;
    UPROPERTY(BlueprintReadOnly, Category="Input")
    ETriggerEvent Phase = ETriggerEvent::None;
    UPROPERTY(BlueprintReadOnly, Category="Input")
    FInputActionValue Value;
    UPROPERTY(BlueprintReadOnly, Category="Input")
    float Elapsed = 0;
    UPROPERTY(BlueprintReadOnly, Category="Input")
    float TriggeredTime = 0;
    UPROPERTY(BlueprintReadOnly, Category="Input")
    bool bForced = false;
};

USTRUCT(BlueprintType)
struct GENERICINPUTSYSTEM_API FGenericInputActionEntry
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Input", meta=(GetOptions="InputNames"))
    FName ID;
    UPROPERTY(EditAnywhere, Category="Input")
    TObjectPtr<UInputAction> Action;
    UPROPERTY(EditAnywhere, Category="Input")
    TArray<ETriggerEvent> Phases = { ETriggerEvent::Started };
};

USTRUCT(BlueprintType)
struct GENERICINPUTSYSTEM_API FGenericInputMappingEntry
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Input")
    TObjectPtr<UInputMappingContext> Context;
    UPROPERTY(EditAnywhere, Category="Input")
    int32 Priority = 0;
};

USTRUCT(BlueprintType)
struct GENERICINPUTSYSTEM_API FGenericInputSet
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, Category="Input")
    FGameplayTag SetTag;
    UPROPERTY(EditAnywhere, Category="Input")
    TArray<FGenericInputMappingEntry> Maps;
    UPROPERTY(EditAnywhere, Category="Input", meta=(TitleProperty="ID"))
    TArray<FGenericInputActionEntry> Actions;
};

UCLASS(BlueprintType)
class GENERICINPUTSYSTEM_API UGenericInputProfile : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, Category="Input")
    TObjectPtr<UEnum> InputEnum;
    UPROPERTY(EditAnywhere, Category="Input")
    FGameplayTag Group;
    UPROPERTY(EditAnywhere, Category="Input", meta=(TitleProperty="SetTag"))
    TArray<FGenericInputSet> Sets;
    UPROPERTY(EditAnywhere, Category="Input", meta=(GetOptions="NativeOptions"))
    FName NativeEnumPath;
    UFUNCTION()
    TArray<FString> NativeOptions() const;
    UFUNCTION()
    TArray<FString> InputNames() const;
    UFUNCTION(CallInEditor, Category="Input")
    void SyncEnumRows();
};

UCLASS(ClassGroup=Input, meta=(BlueprintSpawnableComponent))
class GENERICINPUTSYSTEM_API UGenericInputRouterComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintPure, Category="Generic Input")
    bool IsGroupActive(FGameplayTag Group) const;
    void SetModeGroups(const TArray<FGameplayTag>& NewGroups);
    void InitializeInput(UInputComponent* Component);
    UFUNCTION(BlueprintCallable, Category="Generic Input")
    void SelectInputSet(FGameplayTag Tag);
    UFUNCTION(BlueprintCallable, Category="Generic Input")
    void AcquireGroup(FGameplayTag Group);
    UFUNCTION(BlueprintCallable, Category="Generic Input")
    void ReleaseGroup(FGameplayTag Group);
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    friend class UGenericInputFeatureComponent;
    void Refresh();
    bool AcquireMap(UInputMappingContext* Map, int32 Priority);
    void ReleaseMap(UInputMappingContext* Map);
    struct FUsage { int32 Priority; int32 Count; bool bOwned; };
    TMap<UInputMappingContext*, FUsage> Maps;
    TMap<FGameplayTag,int32> Groups;
    TArray<FGameplayTag> ModeGroups;
    TMap<TPair<const UInputAction*, ETriggerEvent>, TWeakObjectPtr<UGenericInputFeatureComponent>> Consumers;
    TWeakObjectPtr<UEnhancedInputComponent> Input;
    TWeakObjectPtr<UEnhancedInputLocalPlayerSubsystem> Subsystem;
    UPROPERTY(EditAnywhere, Category="Input")
    FGameplayTag SelectedSet;
    bool bClosing = false;
};

UCLASS(Blueprintable, ClassGroup=Input, meta=(BlueprintSpawnableComponent))
class GENERICINPUTSYSTEM_API UGenericInputFeatureComponent : public UActorComponent
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Input")
    TObjectPtr<UGenericInputProfile> InputProfile;
    UPROPERTY(EditDefaultsOnly, Category="Input")
    bool bActivateOnRegister = true;
    UFUNCTION(BlueprintCallable, Category="Generic Input")
    void SetInputEnabled(bool Enabled);
    UFUNCTION(BlueprintPure, Category="Generic Input")
    bool IsInputActive() const { return ActiveSet && BoundInput.IsValid(); }
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    virtual void OnRegister() override;
    virtual void OnUnregister() override;
protected:
    virtual void RegisterInputs() {}
    UFUNCTION(BlueprintImplementableEvent, Category="Generic Input")
    void OnGenericInput(const FGenericInputEvent& Event);

    template<class E, class C, typename... Args>
    void Bind(E ID, void (C::*Method)(Args...))
    {
        if (!ensure(InputProfile && InputProfile->InputEnum == StaticEnum<E>())) return;
        const FName Name(*StaticEnum<E>()->GetNameStringByValue(static_cast<int64>(ID)));
        if constexpr (!std::is_invocable_v<decltype(Method), C*, const FGenericInputEvent&>)
            SimpleCallbacks.Add(Name);
        C* Target = CastChecked<C>(this);
        Callbacks.Add(Name, [Target, Method](const FGenericInputEvent& Event)
        {
            if constexpr (sizeof...(Args) == 0) (Target->*Method)();
            else if constexpr (std::is_invocable_v<decltype(Method), C*, const FGenericInputEvent&>)
                (Target->*Method)(Event);
            else (Target->*Method)(Event.Value);
        });
    }
private:
    friend class UGenericInputRouterComponent;
    friend class UGenericInputStateTreeComponent;
    void Refresh();
    void Clear();
    void Receive(const FInputActionInstance& Instance, FName ID, ETriggerEvent Phase, uint32 Token);
    void Dispatch(const FGenericInputEvent& Event);
    TMap<FName,TFunction<void(const FGenericInputEvent&)>> Callbacks;
    TSet<FName> SimpleCallbacks;
    TMap<FName,FGenericInputEvent> Pending;
    TWeakObjectPtr<UGenericInputRouterComponent> Router;
    TWeakObjectPtr<UEnhancedInputComponent> BoundInput;
    TArray<uint32> Handles;
    TArray<UInputMappingContext*> HeldMaps;
    const FGenericInputSet* ActiveSet = nullptr;
    uint32 Generation = 0;
    bool bReady = false;
    bool bEnabled = true;
};



