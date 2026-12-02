#include "AI/AITask/MVMannequinChaseTask.h"
#include "AI/Controller/MVAIController.h"
#include "GameFramework/Pawn.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/MVActionComponent.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Engine/DataTable.h"
#include "StateTreeExecutionContext.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

static void MannequinChaseStopMovement(AMVAIController* AI, APawn* Pawn)
{
	if (AI) AI->StopMovement();
	if (Pawn) Pawn->ConsumeMovementInputVector();
	if (auto* Character = Cast<ACharacter>(Pawn)) Character->GetCharacterMovement()->StopMovementImmediately();
}

EStateTreeRunStatus FMVMannequinChaseTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	auto* AI = Cast<AMVAIController>(Context.GetOwner());
	auto& Data = Context.GetInstanceData(*this);
	Data.Approach = AI && AI->GetPawn() ? AI->GetPawn()->FindComponentByClass<UMVDuelistApproachComponent>() : nullptr;
	if (Data.Approach.IsValid()) Data.Approach->BeginChase();
	if (Data.Approach.IsValid() && Data.Approach->IsInAttackRange(AI->TargetActor))
	{
		MannequinChaseStopMovement(AI, AI->GetPawn());
	}
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FMVMannequinChaseTask::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	auto* AI = Cast<AMVAIController>(Context.GetOwner());
	APawn* Pawn = AI ? AI->GetPawn() : nullptr;
	if (!Pawn || !IsValid(AI->TargetActor)) return EStateTreeRunStatus::Failed;
	auto& Data = Context.GetInstanceData(*this);
	auto* Approach = Data.Approach.Get();
	if (!Approach) return EStateTreeRunStatus::Failed;
	Approach->TurnTowards(AI->TargetActor, DeltaTime);
	const FVector Direction = AI->TargetActor->GetActorLocation() - Pawn->GetActorLocation();
	if (Approach->IsInAttackRange(AI->TargetActor))
	{
		MannequinChaseStopMovement(AI, Pawn);
		return EStateTreeRunStatus::Succeeded;
	}
	Pawn->AddMovementInput(Direction.GetSafeNormal2D());
	return EStateTreeRunStatus::Running;
}

void FMVMannequinChaseTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	if (auto* Approach = Context.GetInstanceData(*this).Approach.Get()) Approach->StopApproach();
	if (auto* AI = Cast<AMVAIController>(Context.GetOwner())) AI->StopMovement();
}

EStateTreeRunStatus FMVMannequinAttackTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	auto& Data = Context.GetInstanceData(*this);
	Data.Action.Reset();
	Data.Row = NAME_None;
	auto* AI = Cast<AMVAIController>(Context.GetOwner());
	auto* Boss = AI ? Cast<AMVEnemy>(AI->GetPawn()) : nullptr;
	if (!Boss || !IsValid(AI->TargetActor)
		|| !Boss->BossTestAttackTable || !Boss->CombatComponent) return EStateTreeRunStatus::Failed;
	TArray<FName> Rows = Boss->BossTestAttackTable->GetRowNames();
	Rows.Sort(FNameLexicalLess());
	if (Rows.IsEmpty()) return EStateTreeRunStatus::Failed;
	const int32 Index = FMath::Clamp(AI->NextBossAttackChoiceIndex, 0, Rows.Num() - 1);
	FDataTableRowHandle Row;
	Row.DataTable = Boss->BossTestAttackTable;
	Row.RowName = Rows[Index];
	if (!Boss->CombatComponent->TryStartCombatActionFromRowHandle(Row)) return EStateTreeRunStatus::Failed;
	Data.Action = Boss->ActionComponent;
	Data.Row = Row.RowName;
	AI->NextBossAttackChoiceIndex = (Index + 1) % Rows.Num();
	AI->NextBossAttackPreview = Rows[AI->NextBossAttackChoiceIndex];
	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FMVMannequinAttackTask::Tick(FStateTreeExecutionContext& Context, float DeltaTime) const
{
	const auto& Data = Context.GetInstanceData(*this);
	return Data.Action.IsValid() && Data.Action->IsActionRunning() && Data.Action->GetActiveActionRowName() == Data.Row
		? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

void FMVMannequinAttackTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	const auto& Data = Context.GetInstanceData(*this);
	if (Data.Action.IsValid() && Data.Action->GetActiveActionRowName() == Data.Row) Data.Action->CancelActiveAction(0.f);
}
