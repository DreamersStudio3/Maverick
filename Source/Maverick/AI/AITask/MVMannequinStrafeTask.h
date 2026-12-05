#pragma once
#include "StateTreeConditionBase.h"
#include "StateTreeTaskBase.h"
#include "MVMannequinStrafeTask.generated.h"

USTRUCT()
struct FMVMannequinStrafeData
{
	GENERATED_BODY()
	TWeakObjectPtr<class UMVMannequinStrafeComponent> Strafe;
	TWeakObjectPtr<AActor> Target;
};

/** 마네퀸 전용 선회 컴포넌트의 거리·확률·재사용 조건을 StateTree 진입에 연결 */
USTRUCT(meta=(DisplayName="Mannequin Can Strafe"))
struct MAVERICK_API FMVMannequinCanStrafe : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FMVMannequinStrafeData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};

/** 선회 상태 수명만 관리, 실제 이동·주시·종료 복구는 전용 컴포넌트에 위임 */
USTRUCT(meta=(DisplayName="Mannequin Strafe"))
struct MAVERICK_API FMVMannequinStrafeTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FMVMannequinStrafeData;
	FMVMannequinStrafeTask() { bShouldCallTick = true; }
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
};
