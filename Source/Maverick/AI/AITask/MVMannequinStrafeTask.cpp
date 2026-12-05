#include "AI/AITask/MVMannequinStrafeTask.h"
#include "AI/Controller/MVAIController.h"
#include "Combat/Boss/Mannequin/MVMannequinStrafeComponent.h"
#include "GameFramework/Pawn.h"
#include "StateTreeExecutionContext.h"

bool FMVMannequinCanStrafe::TestCondition(FStateTreeExecutionContext& Context) const
{
	const auto* AI = Cast<AMVAIController>(Context.GetOwner());
	auto* Strafe = AI && AI->GetPawn() ? AI->GetPawn()->FindComponentByClass<UMVMannequinStrafeComponent>() : nullptr;
	return Strafe && Strafe->ShouldEnterStrafe(AI->TargetActor);
}

EStateTreeRunStatus FMVMannequinStrafeTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const auto* AI = Cast<AMVAIController>(Context.GetOwner());
	auto& Data = Context.GetInstanceData(*this);
	Data.Strafe = AI && AI->GetPawn() ? AI->GetPawn()->FindComponentByClass<UMVMannequinStrafeComponent>() : nullptr;
	Data.Target = AI ? AI->TargetActor : nullptr;
	return Data.Strafe.IsValid() && Data.Strafe->StartStrafe(Data.Target.Get()) ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Failed;
}

EStateTreeRunStatus FMVMannequinStrafeTask::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	const auto& Data = Context.GetInstanceData(*this);
	const auto* AI = Cast<AMVAIController>(Context.GetOwner());
	return AI && AI->TargetActor == Data.Target.Get() && Data.Strafe.IsValid() && Data.Strafe->UpdateStrafe(DeltaTime)
		? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

void FMVMannequinStrafeTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (auto* Strafe = Context.GetInstanceData(*this).Strafe.Get()) Strafe->StopStrafe();
}
