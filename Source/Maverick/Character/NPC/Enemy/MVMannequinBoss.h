#pragma once

#include "Character/NPC/Enemy/MVEnemy.h"
#include "MVMannequinBoss.generated.h"

class UMVMannequinLocomotionComponent;
class UMVMannequinDodgeChanceComponent;
class UMVMannequinAttackRangeComponent;
class UMVMannequinStrafeComponent;
class UMVMannequinStatTuningComponent;

/** 마네퀸 보스의 Enemy 연결·컴포넌트 조립·걷기 브리지, 이동 표현·공격 감지·회피·사거리 표시는 전용 컴포넌트에 위임 */
UCLASS()
class MAVERICK_API AMVMannequinBoss : public AMVEnemy
{
	GENERATED_BODY()
public:
	AMVMannequinBoss();
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Locomotion")
	TObjectPtr<UMVMannequinLocomotionComponent> BossLocomotion;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Dodge")
	TObjectPtr<UMVMannequinDodgeChanceComponent> DodgeChance;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|AttackRange")
	TObjectPtr<UMVMannequinAttackRangeComponent> AttackRangeDisplay;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Strafe")
	TObjectPtr<UMVMannequinStrafeComponent> StrafeMovement;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Boss|Stats")
	TObjectPtr<UMVMannequinStatTuningComponent> StatTuning;
protected:
	virtual bool ShouldForceWalkGait() const override;
};
