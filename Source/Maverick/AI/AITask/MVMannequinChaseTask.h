#pragma once
#include "StateTreeTaskBase.h"
#include "MVMannequinChaseTask.generated.h"

USTRUCT()
struct FMVMannequinChaseData
{
	GENERATED_BODY()
	TWeakObjectPtr<class UMVDuelistApproachComponent> Approach;
};

/** Approach.AttackRange 밖에서만 추적, 범위 진입 즉시 이동을 정리하고 StateTree의 대시·공격 선택으로 전환 */
USTRUCT(meta=(DisplayName="Mannequin Chase"))
struct MAVERICK_API FMVMannequinChaseTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FMVMannequinChaseData;
	FMVMannequinChaseTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FMVMannequinAttackData
{
	GENERATED_BODY()
	TWeakObjectPtr<class UMVActionComponent> Action;
	FName Row;
};

/** 새 보스의 공격 테이블 순서를 실행하고 액션 완료 후 추적 상태로 돌려준다. */
USTRUCT(meta=(DisplayName="Mannequin Attack"))
struct MAVERICK_API FMVMannequinAttackTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FMVMannequinAttackData;
	FMVMannequinAttackTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
