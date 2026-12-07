#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Struct/MVHitTypes.h"
#include "MVDuelistDodgeChanceComponent.generated.h"

class UAnimMontage;
class UAnimInstance;

/** 공격 알림별 회피 확률·후방 이동 소유. 피격과 몽타주 시작으로 확률 갱신, 애니메이션 방식은 종료·중단 시 이전 루트 모션 모드 복원 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVDuelistDodgeChanceComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UMVDuelistDodgeChanceComponent();
	virtual bool ShouldEvade(AActor* Attacker);
	bool IsEvasionPlaying() const;
	UPROPERTY(EditAnywhere, Category="Dodge", meta=(ClampMin="0", ClampMax="100", Units="%", ToolTip="시작·회피 시작 후의 확률. 실행 중 변경은 다음 회피 시작부터 적용"))
	int32 BaseDodgeChance = 20;
	UPROPERTY(EditAnywhere, Category="Dodge", meta=(ClampMin="0", ClampMax="100", Units="%"))
	int32 HitChanceIncrease = 10;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Dodge")
	TObjectPtr<UAnimMontage> EvasionMontage;
	UPROPERTY(EditDefaultsOnly, Category="Dodge|Dash")
	bool bUseAnimationRootMotion = false;

	UPROPERTY(EditAnywhere, Category="Dodge|Dash", meta=(ClampMin="0", Units="cm", EditCondition="!bUseAnimationRootMotion", EditConditionHides))
	float BackDashDistance = 250.f;

	UPROPERTY(EditAnywhere, Category="Dodge|Dash", meta=(ClampMin="0.01", Units="s", EditCondition="!bUseAnimationRootMotion", EditConditionHides))
	float BackDashDuration = 0.3f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Dodge")
	int32 CurrentDodgeChance = 20;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	TWeakObjectPtr<AActor> Threat;
	uint16 BackDashId = 0;
	void StopBackDash();
	UFUNCTION()
	void OnMontageBlendOut(UAnimMontage* Montage, bool bInterrupted);
	UFUNCTION() void BindOwnerAnimation();
	TWeakObjectPtr<UAnimInstance> BoundAnimation;
	TWeakObjectPtr<UAnimInstance> RootMotionAnimation;
	uint8 PreviousRootMotionMode = 0;
	UFUNCTION() void OnMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	UFUNCTION()
	void OnDamaged(const FMVResolvedHitData& Hit);
	UFUNCTION()
	void OnMontageStarted(UAnimMontage* Montage);
};
