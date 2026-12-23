#include "GenericInputStateTreeComponent.h"
#include "GenericInput.h"
#include "StateTree.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "NativeGameplayTags.h"
#include "StateTreeExecutionContext.h"

namespace GenericMode
{
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Selection, "Input.Group.Selection");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Interaction, "Input.Group.Interaction");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Building, "Input.Group.Building");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Targeting, "Input.Group.Targeting");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(Formation, "Input.Group.Formation");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(UI, "Input.Group.UI");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ToNormal, "Input.Mode.Normal");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ToBuilding, "Input.Mode.Building");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ToTargeting, "Input.Mode.Targeting");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ToFormation, "Input.Mode.Formation");
    UE_DEFINE_GAMEPLAY_TAG_STATIC(ToUI, "Input.Mode.UI");
}

using EMode = EGenericInputMode;

FGameplayTag UGenericInputStateTreeComponent::EventTag(EMode Mode)
{
    switch (Mode)
    {
    case EMode::Normal: return GenericMode::ToNormal;
    case EMode::Building: return GenericMode::ToBuilding;
    case EMode::Targeting: return GenericMode::ToTargeting;
    case EMode::Formation: return GenericMode::ToFormation;
    case EMode::UI: return GenericMode::ToUI;
    default: return {};
    }
}

FGameplayTag UGenericInputStateTreeComponent::GroupTag(EMode Mode)
{
    switch (Mode)
    {
    case EMode::Normal: return GenericMode::Selection;
    case EMode::Building: return GenericMode::Building;
    case EMode::Targeting: return GenericMode::Targeting;
    case EMode::Formation: return GenericMode::Formation;
    case EMode::UI: return GenericMode::UI;
    default: return {};
    }
}

bool UGenericInputStateTreeComponent::IsManagedGroup(FGameplayTag Group)
{
    return Group == GenericMode::Selection || Group == GenericMode::Interaction ||
        Group == GenericMode::Building || Group == GenericMode::Targeting ||
        Group == GenericMode::Formation || Group == GenericMode::UI;
}

UGenericInputStateTreeComponent::UGenericInputStateTreeComponent()
{
    SetStartLogicAutomatically(false);
}

void UGenericInputStateTreeComponent::BeginPlay()
{
    SetStartLogicAutomatically(false);
    Super::BeginPlay();
    bClosing = false;
    const auto* PC = Cast<APlayerController>(GetOwner());
    if (PC && PC->GetLocalPlayer())
    {
        if (!StateTreeRef.GetStateTree() && !DefaultInputTree.IsNull())
            SetStateTree(DefaultInputTree.LoadSynchronous());
        StartLogic();
    }
}

void UGenericInputStateTreeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    bClosing = true;
    Pending.Reset();
    Super::EndPlay(Reason);
}

bool UGenericInputStateTreeComponent::CanEnterMode(EMode Mode) const
{
    if (Mode == EMode::Normal) return true;
    const FGameplayTag Group = GroupTag(Mode);
    if (!Group.IsValid() || !GetOwner()) return false;
    TInlineComponentArray<UGenericInputFeatureComponent*> Features(GetOwner());
    for (const auto* Feature : Features)
    {
        if (IsValid(Feature) && Feature->IsRegistered() && Feature->bReady && Feature->bEnabled &&
            Feature->InputProfile && Feature->InputProfile->Group == Group) return true;
    }
    return false;
}

bool UGenericInputStateTreeComponent::RequestInputMode(EMode Mode)
{
    if (bClosing || !IsRunning() || Pending.IsSet() || !CanEnterMode(Mode)) return false;
    if (Current == Mode) return true;
    Pending = Mode;
    SendStateTreeEvent(EventTag(Mode));
    return true;
}

void UGenericInputStateTreeComponent::EnterMode(EMode Mode)
{
    Pending.Reset();
    const EMode Previous = Current;
    Current = Mode;
    if (Previous != Current)
    {
        if (auto* PC = Cast<APlayerController>(GetOwner()))
            if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
                Subsystem->RequestRebuildControlMappings(FModifyContextOptions(), EInputMappingRebuildType::RebuildWithFlush);
        OnModeChanged.Broadcast(Previous, Current);
    }
    CheckProviders();
}

void UGenericInputStateTreeComponent::CheckProviders()
{
    if (bClosing || Current == EMode::Normal) return;
    if (GetOwner()->IsA<APlayerController>())
    {
        TInlineComponentArray<UGenericInputFeatureComponent*> Features(GetOwner());
        for (const auto* Feature : Features)
            if (IsValid(Feature) && Feature->IsInputActive() && Feature->InputProfile &&
                Feature->InputProfile->Group == GroupTag(Current)) return;
        CancelInputMode();
    }
    else if (!CanEnterMode(Current)) CancelInputMode();
}

EStateTreeRunStatus FGenericModeTask::EnterState(FStateTreeExecutionContext& Context,
    const FStateTreeTransitionResult& Transition) const
{
    auto* Owner = Cast<AActor>(Context.GetOwner());
    auto* Tree = Owner ? Owner->FindComponentByClass<UGenericInputStateTreeComponent>() : nullptr;
    auto* Router = Owner ? Owner->FindComponentByClass<UGenericInputRouterComponent>() : nullptr;
    if (!Tree || !Router) return EStateTreeRunStatus::Failed;
    auto& Data = Context.GetInstanceData(*this);
    Data.Router = Router;
    Data.Held.Reset();
    Data.Held.Add(Tree->GroupTag(Data.Mode));
    if (Data.Mode == EMode::Normal) Data.Held.Add(GenericMode::Interaction);
    Router->SetModeGroups(Data.Held);
    Tree->EnterMode(Data.Mode);
    return EStateTreeRunStatus::Running;
}

void FGenericModeTask::ExitState(FStateTreeExecutionContext& Context,
    const FStateTreeTransitionResult& Transition) const
{
    auto& Data = Context.GetInstanceData(*this);
    if (Data.Router.IsValid())
        Data.Router->SetModeGroups({});
    Data.Held.Reset();
    Data.Router.Reset();
}


