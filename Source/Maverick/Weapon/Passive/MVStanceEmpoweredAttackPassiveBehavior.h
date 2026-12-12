#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StatusEffects/MVStatusEffectBehavior.h"
#include "Struct/MVHitTypes.h"
#include "MVStanceEmpoweredAttackPassiveBehavior.generated.h"

class UMVAbilityBase;
class UMVCombatComponent;
class UMVStatComponent;
class UMVWeaponComponent;
class USoundBase;

/**
 * 쿨다운마다 무기 스탠스를 바꾸고 다음 평타를 강화하는 패시브 행동(아트록스 '죽음의 검' 계열).
 *
 * 라이프사이클:
 * 1. OnApplied: 전투·무기 컴포넌트 사건을 구독하고 쿨다운을 시작한다.
 * 2. 쿨다운 종료: 준비 상태가 되며 ReadyStanceTag 스탠스로 전환하고 ReadySound를 재생한다(평타 세트·로코모션 교체).
 *    공격 도중이면 그 공격 Ability가 끝난 다음 틱까지 미룬다(진행 중 공격은 강화하지 않음).
 * 3. 준비 중 평타 명중: 같은 공격의 각 명중에 대상 최대 체력 비례 피해를 더하고, 피해 처리 뒤 명중음 재생과 더한 피해 비례 회복을 한다.
 *    시전음·휘두름 소리는 Passive 평타 애님 시퀀스의 노티파이가 맡는다.
 * 4. 강화 공격 Ability 종료: 다음 틱에 Default 스탠스로 복귀하고 쿨다운을 다시 시작한다.
 * 5. 쿨다운 중 유효 명중: 공격 하나당 한 번 평타·스킬별 시간만큼 쿨다운을 줄인다.
 * 6. OnRemoved: 구독·타이머를 해제하고, 준비 스탠스였다면 Default로 되돌린다.
 */
UCLASS(BlueprintType, EditInlineNew, meta = (DisplayName = "Stance Empowered Next Basic Attack"))
class MAVERICK_API UMVStanceEmpoweredAttackPassiveBehavior : public UMVStatusEffectBehavior
{
	GENERATED_BODY()

public:
	virtual void OnApplied_Implementation(const FMVStatusEffectInstance& Instance) override;
	virtual void OnRemoved_Implementation(
		const FMVStatusEffectInstance& Instance, EMVStatusEffectRemovalReason RemovalReason) override;
	/** 준비·대기 중 전환은 남은 시간 0으로 보고한다 */
	virtual bool GetCooldownDisplay(float& OutRemaining, float& OutDuration) const override;

protected:
	/** 준비 상태가 되기까지의 시간(초) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (ClampMin = "0.1"))
	float CooldownSeconds = 12.0f;

	/** 준비 상태에서 쓰는 무기 스탠스 역할 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (Categories = "Weapon.Stance"))
	FGameplayTag ReadyStanceTag;

	/** 준비 스탠스로 바뀐 순간 소유자 위치에서 재생할 소리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack|Sound")
	TObjectPtr<USoundBase> ReadySound;

	/** 강화 평타가 피해를 준 명중마다 명중 지점에서 재생할 소리 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack|Sound")
	TObjectPtr<USoundBase> EmpoweredHitSound;

	/** 강화 평타 명중마다 더할 대상 최대 체력 비율 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (ClampMin = "0.0"))
	float BonusDamageMaxHPRatio = 0.05f;

	/** 더한 피해 중 회복할 비율 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (ClampMin = "0.0"))
	float HealRatioOfBonusDamage = 1.0f;

	/** 쿨다운 중 평타 명중 시 줄일 시간(초), 공격 하나당 한 번 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (ClampMin = "0.0"))
	float BasicAttackHitCooldownReduction = 2.0f;

	/** 쿨다운 중 스킬 명중 시 줄일 시간(초), 공격 하나당 한 번 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "StanceEmpoweredAttack", meta = (ClampMin = "0.0"))
	float SkillHitCooldownReduction = 4.0f;

private:
	void HandleOutgoingAttackDamage(const FMVResolvedHitData& HitData, float& InOutDamage);

	UFUNCTION()
	void HandleAttackHitAfterDamage(const FMVResolvedHitData& HitData, UMVAbilityBase* Ability);

	void HandleAttackAbilityEnded(const UMVAbilityBase* EndedAbility);

	void StartCooldown(float Seconds);
	void ReduceCooldown(float Seconds);
	void BecomeReady();
	void EnterReadyStance();
	bool IsOwnerAttacking() const;
	void ConsumeEmpoweredAttack();
	void RestoreDefaultStance() const;
	bool IsOwnerHit(const FMVResolvedHitData& HitData) const;

	UPROPERTY(Transient)
	TWeakObjectPtr<UMVCombatComponent> BoundCombatComponent;

	UPROPERTY(Transient)
	TWeakObjectPtr<UMVWeaponComponent> BoundWeaponComponent;

	FDelegateHandle OutgoingDamageDelegateHandle;
	FDelegateHandle AbilityEndedDelegateHandle;
	FTimerHandle CooldownTimerHandle;

	bool bReady = false;
	bool bReadyPending = false;
	int32 EmpoweredAttackInstanceId = INDEX_NONE;
	int32 LastCooldownReducedAttackInstanceId = INDEX_NONE;
	float PendingHeal = 0.0f;
};
