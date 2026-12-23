#include "GenericInputGroupTask.h"
#include "GameFramework/Actor.h"
#include "StateTreeExecutionContext.h"

EStateTreeRunStatus FGenericInputGroupTask::EnterState(FStateTreeExecutionContext& Context,
    const FStateTreeTransitionResult& Transition) const
{
    auto& Data = Context.GetInstanceData(*this);
    AActor* Actor = Data.Controller ? Data.Controller.Get() : Cast<AActor>(Context.GetOwner());
    auto* Router = Actor ? Actor->FindComponentByClass<UGenericInputRouterComponent>() : nullptr;
    if (!Router || !Data.Group.IsValid()) return EStateTreeRunStatus::Failed;
    Data.Router = Router;
    Data.Held = Data.Group;
    Router->AcquireGroup(Data.Held);
    return EStateTreeRunStatus::Running;
}

void FGenericInputGroupTask::ExitState(FStateTreeExecutionContext& Context,
    const FStateTreeTransitionResult& Transition) const
{
    auto& Data = Context.GetInstanceData(*this);
    if (Data.Router.IsValid()) Data.Router->ReleaseGroup(Data.Held);
    Data.Router.Reset();
}
