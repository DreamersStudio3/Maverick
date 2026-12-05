#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MVMannequinStrafeComponent.generated.h"

class AMVAIController;

/**
 * 마네퀸 전용 선회 이동·방향 선택·재사용 대기 소유, StateTree가 시작·갱신·종료 호출
 * 진입 시 NPC의 주시·회전·입력 상태를 보관하고 일시 걷기 요청, 종료·EndPlay에서 복구
 * 공용 Strafe Task와 플레이어 정책은 변경하지 않으며 충돌·발밑 검사는 기존 대시 경로 유틸리티 재사용
 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVMannequinStrafeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Boss|Strafe") bool bEnabled = true;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0", ClampMax="100", Units="%")) float Chance = 50.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0", Units="cm")) float MinDistance = 300.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="1", Units="cm")) float MaxDistance = 600.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="1", Units="cm")) float DesiredDistance = 400.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0.1", Units="s")) float MinDuration = 1.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0.1", Units="s")) float MaxDuration = 2.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0", Units="s")) float Cooldown = 3.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0", ClampMax="100", Units="%")) float ClockwiseChance = 50.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="1", Units="cm")) float LookAheadDistance = 100.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="1", Units="cm")) float DistanceCorrectionRange = 150.f;
	UPROPERTY(EditAnywhere, Category="Boss|Strafe", meta=(ClampMin="0", ClampMax="1")) float DistanceCorrectionWeight = 0.75f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss|Strafe") bool bIsStrafing = false;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss|Strafe") float CurrentDirection = 0.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss|Strafe") float ElapsedTime = 0.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Boss|Strafe") float ChosenDuration = 0.f;
	UFUNCTION(BlueprintPure, Category="Boss|Strafe") float GetCooldownRemaining() const;
	bool ShouldEnterStrafe(AActor* Target);
	bool StartStrafe(AActor* Target);
	bool UpdateStrafe(float DeltaTime);
	void StopStrafe();
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	bool CanStartStrafe(const AActor* Target) const;
	bool BuildMoveDirection(const AActor* Target, float Sign, FVector& Direction) const;
	bool HasMovePath(const AActor* Target, float Sign, FVector& Direction) const;
	TWeakObjectPtr<AActor> StrafeTarget;
	TWeakObjectPtr<AMVAIController> StrafeController;
	TWeakObjectPtr<AActor> PreviousFocus;
	FVector PreviousFocalPoint = FVector::ZeroVector;
	FRotator PreviousRotationRate = FRotator::ZeroRotator;
	bool bPreviousOrientToMovement = false;
	bool bPreviousControllerDesiredRotation = false;
	bool bPreviousControllerYaw = false;
	bool bPreviousWantsToStrafe = false;
	bool bPreviousWantsToSprint = false;
	bool bReversedForObstacle = false;
	double NextAllowedTime = 0.0;
	uint64 LastDecisionFrame = MAX_uint64;
	TWeakObjectPtr<AActor> LastDecisionTarget;
	bool bLastDecisionResult = false;
};
