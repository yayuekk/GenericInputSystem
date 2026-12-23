#include "GenericInput.h"
#include "GenericInputStateTreeComponent.h"
#include "Components/GameFrameworkComponentManager.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "InputMappingContext.h"

DEFINE_LOG_CATEGORY_STATIC(LogGenericInput, Log, All);

TArray<FString> UGenericInputProfile::NativeOptions() const
{
    TArray<FString> Options;
    for (TObjectIterator<UEnum> It; It; ++It)
        if (It->GetPathName().StartsWith(TEXT("/Script/"))) Options.Add(It->GetPathName());
    Options.Sort();
    Options.Insert(TEXT("None"), 0);
    return Options;
}

TArray<FString> UGenericInputProfile::InputNames() const
{
    TArray<FString> Names;
    if (InputEnum)
    {
        for (int32 I = 0; I < InputEnum->NumEnums(); ++I)
        {
            const FString Name = InputEnum->GetNameStringByIndex(I);
            if (Name.EndsWith(TEXT("_MAX")) || Name == TEXT("MAX")) continue;
#if WITH_EDITOR
            if (InputEnum->HasMetaData(TEXT("Hidden"), I)) continue;
#endif
            Names.Add(Name);
        }
    }
    return Names;
}

void UGenericInputProfile::SyncEnumRows()
{
    Modify();
    if (!NativeEnumPath.IsNone())
    {
        InputEnum = LoadObject<UEnum>(nullptr, *NativeEnumPath.ToString());
        if (!InputEnum) return;
    }
    if (Sets.IsEmpty()) Sets.AddDefaulted();
    for (auto& Set : Sets)
        for (const FString& Name : InputNames())
        {
            FName ID(*Name);
            if (!Set.Actions.ContainsByPredicate([ID](const auto& Row){ return Row.ID == ID; }))
                Set.Actions.AddDefaulted_GetRef().ID = ID;
        }
}

void UGenericInputRouterComponent::BeginPlay()
{
    Super::BeginPlay();
    bClosing = false;
    InitializeInput(GetOwner()->InputComponent);
    UGameFrameworkComponentManager::AddGameFrameworkComponentReceiver(GetOwner());
}

void UGenericInputRouterComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    bClosing = true;
    Refresh();
    UGameFrameworkComponentManager::RemoveGameFrameworkComponentReceiver(GetOwner());
    Super::EndPlay(Reason);
}

void UGenericInputRouterComponent::InitializeInput(UInputComponent* Component)
{
    auto* PC = Cast<APlayerController>(GetOwner());
    auto* Local = PC ? PC->GetLocalPlayer() : nullptr;
    auto* Next = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Local);
    if (Next != Subsystem.Get())
    {
        Input.Reset();
        Refresh();
        Subsystem = Next;
    }
    Input = Cast<UEnhancedInputComponent>(Component);
    Refresh();
}

void UGenericInputRouterComponent::Refresh()
{
    TInlineComponentArray<UGenericInputFeatureComponent*> Features(GetOwner());
    for (auto* Feature : Features)
        if (IsValid(Feature)) Feature->Refresh();
}

void UGenericInputRouterComponent::SelectInputSet(FGameplayTag Tag)
{
    SelectedSet = Tag;
    Refresh();
    if (auto* Tree = GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>()) Tree->CheckProviders();
}

bool UGenericInputRouterComponent::IsGroupActive(FGameplayTag Group) const
{
    if (UGenericInputStateTreeComponent::IsManagedGroup(Group)
        && GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>())
        return ModeGroups.Contains(Group);
    return Groups.Contains(Group);
}

void UGenericInputRouterComponent::SetModeGroups(const TArray<FGameplayTag>& NewGroups)
{
    ModeGroups = NewGroups;
    Refresh();
}

void UGenericInputRouterComponent::AcquireGroup(FGameplayTag Group)
{
    if (Group.IsValid() && ++Groups.FindOrAdd(Group) == 1) Refresh();
}

void UGenericInputRouterComponent::ReleaseGroup(FGameplayTag Group)
{
    int32* Count = Groups.Find(Group);
    if (Count && --*Count == 0)
    {
        Groups.Remove(Group);
        Refresh();
    }
}

bool UGenericInputRouterComponent::AcquireMap(UInputMappingContext* Map, int32 Priority)
{
    if (FUsage* Usage = Maps.Find(Map))
    {
        if (Usage->Priority != Priority)
        {
            UE_LOG(LogGenericInput, Error, TEXT("Priority conflict: %s"), *Map->GetName());
            return false;
        }
        ++Usage->Count;
        return true;
    }
    const bool bOwned = !Subsystem->HasMappingContext(Map);
    Maps.Add(Map, FUsage{Priority, 1, bOwned});
    if (bOwned) Subsystem->AddMappingContext(Map, Priority);
    return true;
}

void UGenericInputRouterComponent::ReleaseMap(UInputMappingContext* Map)
{
    FUsage* Usage = Maps.Find(Map);
    if (Usage && --Usage->Count == 0)
    {
        const bool bOwned = Usage->bOwned;
        Maps.Remove(Map);
        if (bOwned && Subsystem.IsValid()) Subsystem->RemoveMappingContext(Map);
    }
}

void UGenericInputFeatureComponent::BeginPlay()
{
    Super::BeginPlay();
    RegisterInputs();
    bReady = true;
    Refresh();
}

void UGenericInputFeatureComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    bReady = false;
    Clear();
    if (auto* Tree = GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>()) Tree->CheckProviders();
    Super::EndPlay(Reason);
}

void UGenericInputFeatureComponent::OnRegister()
{
    Super::OnRegister();
    Refresh();
}

void UGenericInputFeatureComponent::OnUnregister()
{
    Super::OnUnregister();
    Clear();
    if (auto* Tree = GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>()) Tree->CheckProviders();
}

void UGenericInputFeatureComponent::SetInputEnabled(bool Enabled)
{
    bEnabled = Enabled;
    Refresh();
    if (!Enabled)
        if (auto* Tree = GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>()) Tree->CheckProviders();
}

void UGenericInputFeatureComponent::Refresh()
{
    if (!bReady || !IsRegistered() || !InputProfile || !bEnabled) return Clear();
    auto* R = GetOwner()->FindComponentByClass<UGenericInputRouterComponent>();
    const bool Managed = UGenericInputStateTreeComponent::IsManagedGroup(InputProfile->Group)
        && GetOwner()->FindComponentByClass<UGenericInputStateTreeComponent>();
    if (!R || R->bClosing || !R->Subsystem.IsValid() || !R->Input.IsValid()
        || ((Managed || !bActivateOnRegister) && !R->IsGroupActive(InputProfile->Group))) return Clear();

    const auto& Sets = InputProfile->Sets;
    auto* Set = Sets.FindByPredicate([R](const auto& S){ return S.SetTag == R->SelectedSet; });
    if (!Set) Set = Sets.FindByPredicate([](const auto& S){ return !S.SetTag.IsValid(); });
    if (!Set && !R->SelectedSet.IsValid() && Sets.Num()) Set = &Sets[0];
    if (!Set) return Clear();
    if (ActiveSet == Set && BoundInput == R->Input) return;
    const uint32 Before = Generation;
    Clear();
    if (Generation != Before + 1 || !bReady || !IsRegistered()) return;
    Router = R;
    BoundInput = R->Input;
    ActiveSet = Set;
    for (const auto& Map : Set->Maps)
    {
        if (!Map.Context) continue;
        if (!R->AcquireMap(Map.Context, Map.Priority)) return Clear();
        HeldMaps.Add(Map.Context);
    }

    const auto Names = InputProfile->InputNames();
    TSet<FName> Seen;
    for (const auto& Row : Set->Actions)
    {
        if (!Row.Action || !Names.Contains(Row.ID.ToString()) || Seen.Contains(Row.ID))
        {
            UE_LOG(LogGenericInput, Warning, TEXT("%s: invalid or duplicate row %s"),
                *GetNameSafe(InputProfile), *Row.ID.ToString());
            continue;
        }
        if (SimpleCallbacks.Contains(Row.ID) && Row.Phases.Num() != 1)
        {
            UE_LOG(LogGenericInput, Error, TEXT("%s requires a full event handler"), *Row.ID.ToString());
            continue;
        }
        Seen.Add(Row.ID);
        TSet<ETriggerEvent> Phases;
        for (ETriggerEvent Phase : Row.Phases)
        {
            if (Phase == ETriggerEvent::None || Phases.Contains(Phase)) continue;
            Phases.Add(Phase);
            auto& Consumer = R->Consumers.FindOrAdd({Row.Action.Get(), Phase});
            if (Consumer.IsValid())
            {
                UE_LOG(LogGenericInput, Error, TEXT("%s phase %d already bound by %s, rejected %s"),
                    *Row.Action->GetName(), int32(Phase), *Consumer->GetName(), *GetName());
                continue;
            }
            Consumer = this;
            auto& Binding = BoundInput->BindAction(Row.Action, Phase, this,
                &ThisClass::Receive, Row.ID, Phase, Generation);
            Handles.Add(Binding.GetHandle());
        }
    }
}

void UGenericInputFeatureComponent::Clear()
{
    ++Generation;
    ActiveSet = nullptr;
    if (BoundInput.IsValid())
        for (uint32 Handle : Handles) BoundInput->RemoveBindingByHandle(Handle);
    Handles.Reset();
    BoundInput.Reset();
    if (Router.IsValid())
    {
        for (auto It = Router->Consumers.CreateIterator(); It; ++It)
            if (It.Value().Get() == this || !It.Value().IsValid()) It.RemoveCurrent();
        for (auto* Map : HeldMaps) Router->ReleaseMap(Map);
    }
    HeldMaps.Reset();
    auto Old = MoveTemp(Pending);
    Pending.Reset();
    for (auto& Pair : Old)
    {
        Pair.Value.Phase = ETriggerEvent::Canceled;
        Pair.Value.bForced = true;
        Dispatch(Pair.Value);
    }
}

void UGenericInputFeatureComponent::Receive(const FInputActionInstance& Instance,
    FName ID, ETriggerEvent Phase, uint32 Token)
{
    if (Token != Generation || !ActiveSet) return;
    FGenericInputEvent Event;
    Event.ID = ID;
    Event.Phase = Phase;
    Event.Value = Instance.GetValue();
    Event.Elapsed = Instance.GetElapsedTime();
    Event.TriggeredTime = Instance.GetTriggeredTime();
    if (Phase == ETriggerEvent::Completed || Phase == ETriggerEvent::Canceled)
        Pending.Remove(ID);
    else if (ActiveSet->Actions.ContainsByPredicate([ID](const auto& Row)
        { return Row.ID == ID && Row.Phases.Contains(ETriggerEvent::Canceled) && Row.Phases.Contains(ETriggerEvent::Completed); }))
        Pending.Add(ID, Event);
    Dispatch(Event);
}

void UGenericInputFeatureComponent::Dispatch(const FGenericInputEvent& Event)
{
    if (auto* Callback = Callbacks.Find(Event.ID)) (*Callback)(Event);
    else
    {
        UFunction* Handler = FindFunction(FName(*(TEXT("GIS_Event_") + Event.ID.ToString())));
        UFunction* Signature = StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(ThisClass, OnGenericInput));
        if (Handler && Signature && Handler->IsSignatureCompatibleWith(Signature))
        {
            struct FParams { FGenericInputEvent Event; } Params{Event};
            ProcessEvent(Handler, &Params);
        }
        else OnGenericInput(Event);
    }
}




