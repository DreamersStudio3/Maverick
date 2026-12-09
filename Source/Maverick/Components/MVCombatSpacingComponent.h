#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MVCombatSpacingComponent.generated.h"

class UCapsuleComponent;
class UCharacterMovementComponent;

/**
 * 적과 플레이어 캡슐이 포개지지 않도록 최소 간격(두 캡슐 반경 합 + ExtraGap)을 유지한다.
 * - 결계: BeginPlay에서 소유 캡슐보다 ExtraGap만큼 큰 보이지 않는 캡슐을 붙여 Pawn 이동만 막는다(WorldDynamic, Pawn만 Block, 질의 전용)
 * - 루트 모션: 이동 컴포넌트의 루트 모션 월드 변환 후 처리에 연결해, AttackTarget 쪽 수평 성분만 결계 접촉 직전(ContactMargin)에서 멈춘다. 옆·뒤·수직 성분은 유지
 * - 접촉 해소: 결계는 소유자를 따라 스윕 없이 움직여 상대를 파고들 수 있다. 결계에 맞닿거나 파고든 상대 캡슐은 어느 방향으로도 스윕 이동을 못 하므로, 매 Tick 소유자를 접촉 직전 거리까지 물린다
 * - 우회: 상대(플레이어)의 루트 모션이 결계에 비스듬히 들어가면 들어가는 성분을 결계 둘레 방향으로 돌려 속도를 유지한다(대각 회피 감속 방지). 정면으로 들어가면 멈춤만 한다
 * 소유자 사망 시 결계 충돌을 끄고, EndPlay에서 루트 모션 처리 연결을 해제한다.
 */
UCLASS(ClassGroup = (Maverick), meta = (BlueprintSpawnableComponent))
class MAVERICK_API UMVCombatSpacingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMVCombatSpacingComponent();

	// 두 캡슐이 닿기 전 남겨둘 수평 간격. 0이면 캡슐이 맞닿는 지점에서 멈추고 결계도 만들지 않는다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Spacing", meta = (ClampMin = "0.0", Units = "cm"))
	float ExtraGap = 50.0f;

	// 결계가 켜져 있으면 결계 반경, 아니면 0
	float GetActiveBarrierRadius() const;

	// Mover의 월드 루트 모션 이동이 주변 적 결계에 비스듬히 들어가면 같은 크기로 결계 둘레를 따라 돌게 바꾼다
	static FTransform RedirectRootMotionAroundBarriers(const ACharacter& Mover, const FTransform& RootMotion);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void CreateBarrier();
	UFUNCTION()
	void HandleOwnerDead();
	const ACharacter* GetSpacingTarget(float& OutStopDistance) const;
	FTransform ClampRootMotionToTarget(const FTransform& RootMotion, UCharacterMovementComponent* Movement, float DeltaSeconds) const;

	// 결계와 상대 캡슐이 정확히 맞닿으면 상대가 갇히므로 그보다 조금 앞에서 멈춘다
	static constexpr float ContactMargin = 2.0f;

	UPROPERTY(Transient)
	TObjectPtr<UCapsuleComponent> Barrier;
};
