// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/NoExportTypes.h"
#include "../Public/Interface/MVAbilityInterface.h"
#include "../Public/Tables/MVSkillDataTableColumn.h"
#include "Struct/MVHitTypes.h"

#include "MVAbilityBase.generated.h"

/**
 * CombatComponent가 액션 테이블 row에서 생성해 몽타주 NotifyState 동안 실행하는 Ability 기본 객체.
 *
 * 책임:
 *   - 소유 CombatComponent와 스킬 row 데이터를 보관하고, 선택한 피해 배율에 Ability 기본값을 적용한다.
 *   - 공격별 HitReaction Launch 값을 Ability 기본값 또는 Blueprint override로 제공하고, 스킬 row의 피격 분류·강인도 피해를 HitRequest에 복사한다.
 *   - 공격별 전투 피드백 태그를 스킬 row 값 또는 Ability 기본값으로 제공한다. 셰이크·히트스탑 실행은 CombatFeedbackSubsystem 소유다.
 *   - 액션 실행 중 첫 StartAbility 시점에 Ability 비용을 한 번 소모하고 활성 상태로 전환한다.
 *   - EndAbility 시점에 현재 Notify 구간의 활성 상태를 닫고 체인/쿨다운 타이밍 갱신을 알린다.
 *   - 스탯 회복 pause 구간은 별도 AnimNotifyState가 애니메이션 구간에 맞춰 제어한다.
 *
 * 라이프사이클:
 *   1) CombatComponent가 InitAbility로 row 데이터를 주입한다.
 *   2) CombatComponent가 액션 시작 직전에 PrepareAbilityExecution으로 런타임 상태를 초기화한다.
 *   3) Ability NotifyState Begin에서 StartAbility가 호출되어 비용을 소모하고 Ability를 활성화한다.
 *   4) Ability NotifyState End에서 EndAbility가 호출되어 활성 상태를 정리한다.
 */

class UActorComponent;
class AMVCharacterBase;

UCLASS(Blueprintable, meta = (ShowWorldContextPin))
class MAVERICK_API UMVAbilityBase : public UObject, public IMVAbilityInterface
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable)
	void SetOwner(UActorComponent* Owner);

	UFUNCTION(BlueprintCallable, BlueprintPure)
	UActorComponent* GetOwner();

	UFUNCTION(BlueprintCallable, BlueprintPure)
	AMVCharacterBase* GetOwnerCharacter();

	UFUNCTION(BlueprintCallable)
	void InitAbility(const FMVSkillDataTableColumn& Data);

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, BlueprintPure, Category = "Maverick|Ability|Launch")
	FMVHitLaunchData GetHitLaunchData() const;
	virtual FMVHitLaunchData GetHitLaunchData_Implementation() const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Ability|Attack")
	void SetAttackInstanceId(int32 InAttackInstanceId) { AttackInstanceId = InAttackInstanceId; }

	UFUNCTION(BlueprintPure, Category = "Maverick|Ability|Attack")
	int32 GetAttackInstanceId() const { return AttackInstanceId; }

	void SetExecutionSource(int32 InSkillIndex, const FGameplayTag& InWeaponItemTag)
	{
		SourceSkillIndex = InSkillIndex;
		SourceWeaponItemTag = InWeaponItemTag;
	}

	int32 GetSourceSkillIndex() const { return SourceSkillIndex; }
	const FGameplayTag& GetSourceWeaponItemTag() const { return SourceWeaponItemTag; }
	float GetConsumedMPThisExecution() const { return ConsumedMPThisExecution; }

	// Ability에 설정한 Launch 값을 HitRequest에 복사한다. HitReaction row에서 bUseLaunch를 켜면 이 값으로 밀림이 걸린다.
	UFUNCTION(BlueprintCallable, Category = "Maverick|Ability|Hit")
	void ApplyHitLaunchDataToResolveRequest(UPARAM(ref) FMVHitResolveRequest& Request) const;

	// 스킬 row의 적 공격 피격 분류·강인도 피해를 HitRequest에 복사한다. 분류가 None이면 데이터 누락으로 보고 경고를 남긴다.
	UFUNCTION(BlueprintCallable, Category = "Maverick|Ability|Hit")
	void ApplyRowHitToResolveRequest(UPARAM(ref) FMVHitResolveRequest& Request) const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Ability|Status Effect")
	void ApplyOnHitStatusEffect(const FMVResolvedHitData& HitData);

	void PrepareAbilityExecution();
	int32 GetAbilityNotifyInstanceId() const { return AbilityNotifyInstanceId; }
	void SetAbilityNotifyInstanceId(int32 InstanceId) { AbilityNotifyInstanceId = InstanceId; }

	// 몽타주 시작 전 특수 스킬의 사용 조건 확인, 기본 Ability는 항상 허용
	virtual bool CanActivateAbility() { return true; }
	bool IsBossAttackTest() const { return bBossAttackTest; }

	virtual void StartAbility_Implementation(int32 AbilityIndex) override;
	virtual void EndAbility_Implementation() override;

	// 스킬 row FeedbackTag가 있으면 그 값을, 없으면 Ability 기본값을 반환한다. 둘 다 비면 피격 반응 기반 폴백이 적용된다.
	UFUNCTION(BlueprintPure, Category = "Maverick|Ability|Feedback")
	FGameplayTag GetFeedbackTag() const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Attack")
	void TryVamp(float FinalDamage);

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings", meta = (ExposeOnSpawn = "true"))
	TObjectPtr<UActorComponent> OwnerComponent;
	
	UPROPERTY(BlueprintReadOnly)
	FMVSkillDataTableColumn AbilityData;

	// Ability별 기본 Launch 값. Distance는 총 목표거리라 500, Duration 3을 넣으면 초당 약 166.7cm씩 밀리고, VerticalSpeed가 있으면 위로도 뜬다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Settings|Launch")
	FMVHitLaunchData HitLaunchData;

	// 스킬 row FeedbackTag가 비었을 때 쓰는 Ability 기본 피드백 태그.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Settings|Feedback", meta = (Categories = "Feedback"))
	FGameplayTag DefaultFeedbackTag;

	UPROPERTY(Transient)
	bool bAbilityActive = false;

	UPROPERTY(Transient)
	bool bAbilityCostConsumed = false;

	UPROPERTY(Transient)
	int32 AttackInstanceId = INDEX_NONE;

	UPROPERTY(Transient)
	int32 SourceSkillIndex = INDEX_NONE;

	UPROPERTY(Transient)
	FGameplayTag SourceWeaponItemTag;

	UPROPERTY(Transient)
	float ConsumedMPThisExecution = 0.0f;

protected:
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (InlineEditConditionToggle))
	bool bOverrideDamageMultiplier = false;

	/** 무기 AttackPower로 HP 피해를 계산할 때 사용할 배율. 체크를 끄면 스킬 Row 값을 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (EditCondition = "bOverrideDamageMultiplier", ClampMin = "0.0", DisplayName = "Damage Multiplier"))
	float DamageMultiplierOverride = 1.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (InlineEditConditionToggle))
	bool bOverridePoiseAmountMultiplier = false;

	/** 무기 WeaponPoise에 곱할 배율. 체크를 끄면 스킬 Row 값을 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (EditCondition = "bOverridePoiseAmountMultiplier", ClampMin = "0.0", DisplayName = "Poise Amount Multiplier"))
	float PoiseAmountMultiplierOverride = 0.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (InlineEditConditionToggle))
	bool bOverrideGroggyDamageMultiplier = false;

	/** 무기 AttackPower로 그로기 누적량을 계산할 때 사용할 배율. 체크를 끄면 스킬 Row 값을 사용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Settings|Damage", meta = (EditCondition = "bOverrideGroggyDamageMultiplier", ClampMin = "0.0", DisplayName = "Groggy Damage Multiplier"))
	float GroggyDamageMultiplierOverride = 1.0f;

private:
	friend class UMVCombatComponent;
	bool bBossAttackTest = false;
	bool TryConsumeAbilityCost();
	int32 AbilityNotifyInstanceId = INDEX_NONE;
};
