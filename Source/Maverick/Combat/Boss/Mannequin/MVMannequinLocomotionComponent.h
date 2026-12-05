#pragma once

#include "Components/ActorComponent.h"
#include "MVMannequinLocomotionComponent.generated.h"

class UAnimInstance;

/**
 * 마네퀸 보스의 플레이어 이동 레이어 연결과 원거리·선회 중 걷기 요청 소유
 * BeginPlay에서 메시 초기화 구독·레이어 연결, AnimInstance 교체 시 재연결, EndPlay에서 구독 해제
 * 실제 gait·속도 계산은 CharacterBase와 StatComponent의 기존 경로 사용
 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVMannequinLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UMVMannequinLocomotionComponent();
	UPROPERTY(EditDefaultsOnly, Category="Boss|Locomotion")
	TSubclassOf<UAnimInstance> LocomotionLayer;
	UPROPERTY(EditAnywhere, Category="Boss|Locomotion", meta=(ClampMin="0", Units="cm", ToolTip="이 거리 초과에서는 걷고 이내에서는 달림. 0이면 원거리 걷기 비활성화. 공격 범위 안의 행동은 StateTree가 우선 처리"))
	float WalkDistance = 1000.f;
	bool ShouldWalk() const;
	void SetStrafeWalkRequested(bool bRequested) { bStrafeWalkRequested = bRequested; }
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION() void LinkPlayerLayer();
	TWeakObjectPtr<UAnimInstance> LinkedMainInstance;
	bool bStrafeWalkRequested = false;
};
