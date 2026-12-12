// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/MVStatComponent.h"
#include "Components/ActorComponent.h"
#include "Public/Tables/MVSkillDataTableColumn.h"
#include "Public/Enum/MVCombatActionTypes.h"
#include "Public/Enum/MVDodgeKind.h"
#include "Public/Enum/MVSkillSlot.h"
#include "Components/MVInputManagerComponent.h"
#include "Interface/MVActionInputHandlerInterface.h"
#include "Struct/MVHitTypes.h"
#include "Weapon/Skill/MVSkillSelectionTypes.h"

#include "MVCombatComponent.generated.h"

class UMVAbilityBase;
class AMVProjectileBase;
class UMVProjectileExecutionTracker;
struct FMVProjectileExecutionRecord;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMVOnActivePassiveChanged);

// 기존 Ability와 패시브가 사용하는 Q/R/W/E 번호. 새 맵의 키와는 별개다.
namespace MVCombatSkillSlots
{
	inline constexpr int32 Q = 0;
	inline constexpr int32 R = 1;
	inline constexpr int32 W = 2;
	inline constexpr int32 E = 3;
	inline constexpr int32 Count = 4;
}

USTRUCT(BlueprintType)
struct FMVCombatActionEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Event")
	TObjectPtr<AActor> Instigator = nullptr;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Event")
	EMVCombatActionTypes ActionType = EMVCombatActionTypes::None;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Event")
	EMVSkillSlot SkillSlot = EMVSkillSlot::NONE;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Event")
	FName ActionTableName = NAME_None;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Event")
	FName ActionRowName = NAME_None;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMVOnCombatActionEvent, const FMVCombatActionEvent&, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMVOnAttackMissed, UMVAbilityBase*, MissedAbility);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMVOnValidatedAttackHit, const FMVResolvedHitData&, HitData, UMVAbilityBase*, Ability);
DECLARE_MULTICAST_DELEGATE_TwoParams(FMVOnModifyOutgoingAttackDamage, const FMVResolvedHitData&, float&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FMVOnModifyOutgoingCriticalChance, const FMVResolvedHitData&, float&);
DECLARE_MULTICAST_DELEGATE_OneParam(FMVOnAttackAbilityEnded, const UMVAbilityBase*);

/**
 * 한 슬롯의 구성과 실행 상태. Combat이 보관하며 구성 변경 성공 시에만 교체한다.
 * Ready는 전체 연계 인스턴스를, Prototype은 표와 시작 행만 보관한다.
 * LoadoutRevision은 이전 투사체 결과가 새 구성의 실행 상태를 바꾸지 못하게 구분한다.
 */
USTRUCT(BlueprintType)
struct FMVSkillEntry
{
	GENERATED_BODY()

public:
	/** Prototype은 선택 행만 보존하고 실행 인스턴스를 만들지 않는다. */
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	EMVSkillImplementationState ImplementationState = EMVSkillImplementationState::Ready;

	// Indicates if this is a chained skill
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bIsChained = false;

	// For simple skills: single ability instance
	// For chained skills: multiple ability instances (one per stage)
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	TArray<TObjectPtr<UMVAbilityBase>> AbilityInstances;

	// For simple skills: single row name
	// For chained skills: multiple row names in progression order
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	TArray<FName> SkillRowNames;

	// DataTable reference
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	TObjectPtr<UDataTable> DataTable = nullptr;

	// 현재 슬롯 구성과 연계 전체를 묶는 사용 회차. 투사체의 지연 적중 출처로 복사한다.
	uint64 LoadoutRevision = 0;
	uint64 CurrentUseId = 0;

	// Main cooldown duration (applies to entire skill or chain)
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float MainCooldownDuration = 0.0f;

	// Last time this skill was used
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float LastUsedTime = 0.0f;

	// 음수는 아직 주 쿨타임을 시작하지 않았다는 뜻이다.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Skill")
	float MainCooldownEndTime = -1.0f;

	// 이번 스킬 사용에서 주 쿨타임 환원이 성공했는지 기록한다.
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Skill")
	bool bMainCooldownRefundedForCurrentUse = false;

	// For chained skills: current stage index
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	int32 CurrentChainStageIndex = 0;

	// For chained skills: whether chain is currently active
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bChainActive = false;

	// For chained skills: time when current stage started
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float LastStageActivationTime = 0.0f;

	// For chained skills: when input window closes for current stage
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float InputWindowCloseTime = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bCurrentStageHitConfirmed = false;

	/**
	 * Tempo 연계: 단계 사이 쿨다운 없이, 단계 어빌리티가 끝난 뒤 StageWindowAfterEnd초 동안 다음 단계를 받는다.
	 * 쿨다운(MainCooldownDuration)은 연계 첫 단계 시작부터 세며, 연계가 끊기거나 끝나면 남은 시간만큼 돈다.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	bool bStageWindowUntilAbilityEnd = false;

	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float StageWindowAfterEnd = 3.0f;

	/** 이번 연계의 첫 단계 시작 시각 */
	UPROPERTY(BlueprintReadOnly, Category = "Skill")
	float ChainStartTime = 0.0f;

public:
	// Get current ability (for simple skills or current chain stage)
	UMVAbilityBase* GetCurrentAbility() const
	{
		if (AbilityInstances.IsValidIndex(CurrentChainStageIndex))
		{
			return AbilityInstances[CurrentChainStageIndex];
		}
		return nullptr;
	}

	// Get current skill data (for simple skills or current chain stage)
	const FMVSkillDataTableColumn* GetCurrentSkillData() const
	{
		if (!DataTable || !SkillRowNames.IsValidIndex(CurrentChainStageIndex))
		{
			return nullptr;
		}
		const FMVSkillDataTableColumn* SkillData = DataTable->FindRow<FMVSkillDataTableColumn>(SkillRowNames[CurrentChainStageIndex], TEXT(""));
		if (SkillData)
		{
			return SkillData;
		}
		return nullptr;
	}

	bool ContainsAbility(const UMVAbilityBase* Ability) const
	{
		if (!Ability)
		{
			return false;
		}

		for (const TObjectPtr<UMVAbilityBase>& AbilityInstance : AbilityInstances)
		{
			if (AbilityInstance.Get() == Ability)
			{
				return true;
			}
		}

		return false;
	}

	// Get current row name (for simple skills or current chain stage)
	FName GetCurrentRowName() const
	{
		if (SkillRowNames.IsValidIndex(CurrentChainStageIndex))
		{
			return SkillRowNames[CurrentChainStageIndex];
		}
		return NAME_None;
	}

	FDataTableRowHandle GetCurrentActionRowHandle() const
	{
		FDataTableRowHandle RowHandle;
		RowHandle.DataTable = DataTable.Get();
		RowHandle.RowName = GetCurrentRowName();
		return RowHandle;
	}

	void BeginMainCooldown(float CurrentTime)
	{
		LastUsedTime = CurrentTime;
		MainCooldownEndTime = bMainCooldownRefundedForCurrentUse
			? CurrentTime
			: CurrentTime + FMath::Max(0.0f, MainCooldownDuration);
	}

	/** Tempo 연계 쿨다운: 첫 단계 시작부터 MainCooldownDuration. 이미 흐른 시간만큼 남은 쿨다운이 줄어든다. */
	void BeginChainCooldownFromStart()
	{
		LastUsedTime = ChainStartTime;
		MainCooldownEndTime = bMainCooldownRefundedForCurrentUse
			? ChainStartTime
			: ChainStartTime + FMath::Max(0.0f, MainCooldownDuration);
	}

	/** Tempo 연계 창이 지났으면 연계를 끝내고 쿨다운을 건다. 끝냈으면 true */
	bool ExpireStageWindowIfNeeded(float CurrentTime)
	{
		if (!bStageWindowUntilAbilityEnd || !bChainActive || CurrentTime < InputWindowCloseTime)
		{
			return false;
		}
		BeginChainCooldownFromStart();
		ResetChain();
		return true;
	}

	float GetMainCooldownRemaining(float CurrentTime) const
	{
		if (MainCooldownDuration <= 0.0f || MainCooldownEndTime < 0.0f)
		{
			return 0.0f;
		}

		return FMath::Clamp(
			MainCooldownEndTime - CurrentTime,
			0.0f,
			MainCooldownDuration);
	}

	// Check if main cooldown is ready
	bool IsMainCooldownReady(float CurrentTime) const
	{
		return GetMainCooldownRemaining(CurrentTime) <= KINDA_SMALL_NUMBER;
	}

	// Check if input window is valid for chain advancement
	bool IsInputWindowValid(float CurrentTime) const
	{
		if (!bChainActive)
		{
			return false;
		}
		return CurrentTime < InputWindowCloseTime;
	}

	// Get remaining time in input window
	float GetRemainingInputWindowTime(float CurrentTime) const
	{
		if (!bChainActive)
		{
			return 0.0f;
		}
		float Remaining = InputWindowCloseTime - CurrentTime;
		return FMath::Max(0.0f, Remaining);
	}

	// Check if inter-stage cooldown is valid for chain advancement
	bool IsInterStageCooldownValid(float CurrentTime) const
	{
		if (!bChainActive || !SkillRowNames.IsValidIndex(CurrentChainStageIndex))
		{
			return false;
		}
		const FMVSkillDataTableColumn* CurrentData = GetCurrentSkillData();
		if (!CurrentData)
		{
			return false;
		}
		if (bStageWindowUntilAbilityEnd)
		{
			return true;
		}
		return (CurrentTime - LastStageActivationTime) >= CurrentData->InterStageCooldown;
	}

	/** 현재 단계 입력 창을 연다. Tempo 연계는 단계 어빌리티가 끝날 때까지 열어 두고, 끝나는 시점에 남은 시간을 정한다. */
	void OpenStageInputWindow(float CurrentTime)
	{
		if (bStageWindowUntilAbilityEnd)
		{
			InputWindowCloseTime = MAX_flt;
			return;
		}
		if (const FMVSkillDataTableColumn* CurrentData = GetCurrentSkillData())
		{
			InputWindowCloseTime = CurrentTime
				+ FMath::Max(0.0f, CurrentData->InterStageCooldown)
				+ FMath::Max(0.0f, CurrentData->InputWindowDuration);
		}
	}

	// Reset chain to stage 0
	void ResetChain()
	{
		CurrentChainStageIndex = 0;
		bChainActive = false;
		bCurrentStageHitConfirmed = false;
		LastStageActivationTime = 0.0f;
		InputWindowCloseTime = 0.0f;
	}

	// Activate chain (start from stage 0)
	void ActivateChain(float CurrentTime)
	{
		// If Chain exist(2+ Chained Skills)
		if (bIsChained && AbilityInstances.Num() > 1)
		{
			CurrentChainStageIndex = 0;
			bChainActive = true;
			LastStageActivationTime = CurrentTime;
			ChainStartTime = CurrentTime;
			bCurrentStageHitConfirmed = false;

			OpenStageInputWindow(CurrentTime);
		}
		// if Simple Skill or invalid Skill
		else
		{
			bChainActive = false;
			BeginMainCooldown(CurrentTime);
			bCurrentStageHitConfirmed = false;
			return;
		}
	}

	void StartPostAbilityResetWindow(float CurrentTime)
	{
		if (bChainActive)
		{
			const FMVSkillDataTableColumn* CurrentData = GetCurrentSkillData();

			if (!CurrentData)
			{
				return;
			}

			LastStageActivationTime = CurrentTime;

			if (CurrentData->ChainAdvancePolicy == EMVChainAdvancePolicy::OnHitConfirmed)
			{
				return;
			}

			if (CurrentData)
			{
				InputWindowCloseTime = CurrentTime
					+ FMath::Max(0.0f, CurrentData->InterStageCooldown)
					+ FMath::Max(0.0f, CurrentData->InputWindowDuration);
			}
			return;
		}

		BeginMainCooldown(CurrentTime);
	}

	// Advance to next stage in chain
	bool TryAdvanceChainStage(float CurrentTime)
	{
		if (!bChainActive || !bIsChained)
		{
			return false;
		}

		// Check if at last stage
		if (CurrentChainStageIndex >= AbilityInstances.Num() - 1)
		{
			bChainActive = false;
			bCurrentStageHitConfirmed = false;
			if (bStageWindowUntilAbilityEnd)
			{
				BeginChainCooldownFromStart();
			}
			else
			{
				BeginMainCooldown(CurrentTime);
			}
			CurrentChainStageIndex = 0;
			return false; // Chain complete
		}

		CurrentChainStageIndex++;
		LastStageActivationTime = CurrentTime;
		bCurrentStageHitConfirmed = false;

		OpenStageInputWindow(CurrentTime);

		return true;
	}
};

/** Read-only UI projection of one player skill slot. */
USTRUCT(BlueprintType)
struct FMVSkillSlotRuntimeState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bAvailable = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bLoadoutAvailable = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bGaugeControlled = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bGaugeReady = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bUsable = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bChainActive = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bOnCooldown = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	bool bChainTimerVisible = false;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	int32 ActiveStackIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	int32 StackSize = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	int32 ChainTimerIconIndex = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float CooldownRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float CooldownDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float ChainWindowRemaining = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float ChainWindowDuration = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float GaugeCurrent = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float GaugeMax = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Combat|Skill UI")
	float GaugeRatio = 0.0f;
};

class UMVActionComponent;
class UMVStatComponent;

/** 확정 전 Charge LeadIn의 Action Instance와 확정 시 넘어갈 Attack 섹션. 확정·해제·취소·교체 시 초기화한다. */
struct FMVCombatChargePreparation
{
	int32 ActionInstanceId = INDEX_NONE;
	int32 ChargeStageIndex = INDEX_NONE;
	FName AttackSection;
};

/** 약공·차지 공유 입력에서 LeadIn 진입 전 탭 판정 단계. 누름에서 시작해 차지 진입·해제·취소 시 None으로 돌아간다. */
enum class EMVCombatLightChargeInputState : uint8
{
	None,
	AwaitingTap,
	LightOnRelease
};

/**
 * 캐릭터의 공격·실행형 스킬과 장착 Passive Ability 런타임을 소유하는 전투 컴포넌트.
 *
 * 실행형 Ability는 Action·AnimNotify 흐름에서 시작·종료하고, Passive Ability는 별도 슬롯에서
 * ApplyPassiveSkill과 ClearPassiveSkill로 직접 시작·종료한다. Passive 교체 요청은 기존 인스턴스를
 * 먼저 해제하며 신규 적용 실패 시 공석을 정상 상태로 유지한다. EndPlay에서는 활성 Passive를
 * 반드시 종료하지만 사망만으로는 해제하지 않는다.
 * 무기별 Basic Attack과 장착 Skill Row는 WeaponComponent를 단일 진입점으로 조회한다.
 * 약공·차지는 한 입력을 공유한다. 탭은 약공, 탭 임계를 넘긴 누름은 허용 단계에서만 LeadIn에
 * 진입하고, LeadIn이 끝나거나 해제하는 즉시 차지로 확정한다. 두 체인은 섞여도 각자 단계를 유지하며,
 * 유형이 바뀔 때는 직전 스윙이 끝난 쪽에서 시작하는 행을 진행 단계부터 찾아 고른다.
 * 스타일 변경은 전체 액션 맵을, 아이템·종류 변경은 패시브 슬롯을 갱신한다.
 * 공격 시작 때 패시브 적용 식별값을 보관해 교체 전 공격이 새 패시브를 발동하지 않게 한다.
 * 투사체의 공격 기록과 동작 종료 뒤 남은 탄 관리는 내부 추적 객체에 맡긴다.
 * QWER 선택 교체는 진행 상태와 전체 정의 검증 뒤 확정하며 Prototype 실행과 비용 지불을 차단한다.
 */
UCLASS(Blueprintable, ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class MAVERICK_API UMVCombatComponent : public UActorComponent, public IMVActionInputHandlerInterface
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMVCombatComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Public API
public:
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Combat|Action")
	bool TryBasicCombatAction(EMVCombatActionTypes InActionType, FName StartSection = NAME_None);

	UFUNCTION(BlueprintCallable, Category = "Maverick|Combat|Action")
	bool TrySkillCombatAction(EMVSkillSlot SkillSlot, FName StartSection = NAME_None);

	/** AI 전투 행의 Ability 준비·액션 시작 진입점; 실행 중 액션 교체 제외, 향후 무기 스킬 정의 경로로 전환 */
	UFUNCTION(BlueprintCallable, Category = "Action")
	bool TryStartCombatActionFromRowHandle(const FDataTableRowHandle& RowHandle, FName StartSection = NAME_None);
	bool TryStartBossAttackTest(const FDataTableRowHandle& RowHandle);
	/** 회피 도메인이 회피 액션 시작 성공 직후 호출. 해당 Action Instance 동안 회피 종류별 후속 약공 문맥으로 사용 */
	void NotifyDodgeStarted(int32 DodgeActionInstanceId, EMVDodgeKind DodgeKind);

	UFUNCTION(BlueprintPure, Category = "Maverick|Combat|Skill UI")
	bool GetSkillSlotRuntimeState(EMVSkillSlot SkillSlot, FMVSkillSlotRuntimeState& OutState) const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Combat|Passive Skill")
	bool ApplyPassiveSkill(const FDataTableRowHandle& PassiveSkillRowHandle);

	UFUNCTION(BlueprintCallable, Category = "Maverick|Combat|Passive Skill")
	void ClearPassiveSkill();

	UFUNCTION(BlueprintPure, Category = "Maverick|Combat|Passive Skill")
	UMVAbilityBase* GetActivePassiveSkill() const { return ActivePassiveAbilityInstance.Get(); }

	/** 적용·해제·외부 종료 알림. 교체 중 여러 번 발생할 수 있으므로 수신자는 최종 상태를 조회한다. */
	UPROPERTY(BlueprintAssignable, Category = "Maverick|Combat|Passive Skill")
	FMVOnActivePassiveChanged OnActivePassiveChanged;

	UFUNCTION(BlueprintPure, Category = "Maverick|Combat|Passive Skill")
	FDataTableRowHandle GetActivePassiveSkillRowHandle() const { return ActivePassiveSkillRowHandle; }

	// 공격이 시작될 때 활성화된 패시브가 현재도 같은 실행 객체인지 확인한다.
	bool IsAttackFromCurrentPassiveActivation(const FMVResolvedHitData& HitData) const;
	bool IsAttackFromCurrentPassiveActivation(const UMVAbilityBase* Ability) const;

	// 진행 중인 주 쿨타임의 남은 시간을 횟수만큼 비율로 줄인다.
	UFUNCTION(BlueprintCallable, Category = "Maverick|Combat|Cooldown")
	bool ReduceSkillMainCooldown(
		int32 SkillIndex,
		float ReductionFraction,
		int32 TriggerCount,
		float& OutBeforeSeconds,
		float& OutAfterSeconds);

	// 현재 무기에서 주 쿨타임이 진행 중인 스킬에만 감소를 적용한다.
	int32 ReduceOngoingSkillMainCooldowns(
		float ReductionFraction,
		int32 TriggerCount);

	// 같은 스킬 사용 회차의 공격에 한 번만 주 쿨타임 환원을 승인한다.
	// 성공한 호출만 MP 환원과 짝을 이루며, 이미 끝난 쿨타임도 유효한 사용으로 취급한다.
	bool RefundSkillMainCooldownForExecution(
		int32 SkillIndex,
		const UMVAbilityBase* SourceAbility);

	void HandleAbilityEnded(const UMVAbilityBase* EndedAbility);
	bool BeginAbilityFollowUp(const UMVAbilityBase* Ability);
	bool IsAbilityFollowUpActive(const UMVAbilityBase* Ability, int32 AttackInstanceId) const;
	/** 연계 입력 창이 열려 있는지. */
	bool IsChainInputWindowOpen(const FMVSkillEntry& Entry, float CurrentTime) const;
	void FinishAbilityFollowUp(const UMVAbilityBase* Ability, int32 AttackInstanceId);

	// 같은 동작의 다음 발사 Notify가 시작되면 종료 대기 상태를 다시 연다.
	void NotifyProjectileAbilityStarted(const UMVAbilityBase* StartedAbility);

	// 발사체의 충돌을 켜기 전에 호출한다.
	bool RegisterLaunchedProjectile(
		AMVProjectileBase* Projectile,
		UMVAbilityBase* SourceAbility);

	UFUNCTION()
	void HandleHitResolved(const FMVResolvedHitData& HitData);

	UFUNCTION()
	void HandleHitDeliveryFinished(const FMVResolvedHitData& HitData);

	// 실행된 Ability가 현재 무기의 평타 목록에 속하는지 확인한다.
	bool IsBasicAttackAbility(const UMVAbilityBase* Ability) const;

	void ApplyOutgoingAttackDamageModifiers(FMVResolvedHitData& HitData);
	void ApplyOutgoingCriticalChanceModifiers(const FMVResolvedHitData& HitData, float& InOutChance);

	// Call When Character Change Weapon --> have to receive Event from Character
	UFUNCTION(BlueprintCallable, Category = "Combat|Weapon")
	void ChangeWeapon(FGameplayTag NewWeaponType);

	/** 무기 스탠스가 바뀌어 평타 세트만 다시 만들 때 호출 */
	void RefreshBasicAttacks() { ResetBasicAttackMap(); }

	void RefreshSkillSlot(EMVSkillSlot SkillSlot);
	/** 진행 중 상태 확인과 전체 구성 성공 뒤 한 슬롯만 교체. 실패 시 기존 자료 유지. */
	EMVSkillSelectionStatus TryReplaceSkillSlot(EMVSkillSlot Slot, const FDataTableRowHandle& Row);
	bool IsSkillSlotExecutable(EMVSkillSlot Slot) const;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Combat|Event")
	FMVOnCombatActionEvent OnCombatActionStarted;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Combat|Event")
	FMVOnAttackMissed OnAttackMissed;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Combat|Event")
	FMVOnValidatedAttackHit OnValidatedAttackHit;

	// 원래 타격의 피해자 처리가 끝난 유효 공격 명중
	UPROPERTY(BlueprintAssignable, Category = "Maverick|Combat|Event")
	FMVOnValidatedAttackHit OnValidatedAttackHitAfterDamage;

	FMVOnModifyOutgoingAttackDamage OnModifyOutgoingAttackDamage;
	FMVOnModifyOutgoingCriticalChance OnModifyOutgoingCriticalChance;
	/** 평타·스킬 Ability가 후속 처리까지 끝났을 때. 스탠스 복귀처럼 공격 도중 바꾸면 안 되는 처리를 미룰 때 사용 */
	FMVOnAttackAbilityEnded OnAttackAbilityEnded;

protected:
	virtual bool TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput) override;
	virtual bool TryHandleHoldActionInput(
		FGameplayTag ActionInputTag,
		EMVActionInputPhase Phase,
		float HeldSeconds,
		FVector2D ControllerSpaceInput,
		bool bHasMovementInput) override;
	bool ChooseTryCombatAction(FGameplayTag ActionInputTag);
	bool IsCombatActionInputTag(FGameplayTag ActionInputTag) const;

	bool CanStartCombatAction() const;
	bool TryBasicAttack(EMVCombatActionTypes ActionType, FName StartSection = NAME_None,
		bool bForceTransition = false, float BlendOutTime = 0.1f);
	bool TrySkill(EMVSkillSlot SkillSlot, FName StartSection = NAME_None);

	// Call when Beginplay or Change Weapon Style
	void RefreshActionMaps();
	
	void ResetBasicAttackMap();
	void ResetSkillMap();
private:
	// AI 직접 실행 Ability의 GC 보존; 다음 직접 액션 시작 시 교체
	UPROPERTY(Transient)
	FMVSkillEntry DirectActionEntry;

	bool BuildSkillEntryFromRowHandle(const FDataTableRowHandle& StartingRowHandle, FMVSkillEntry& OutEntry);
	bool TryStartDirectCombatAction(const FDataTableRowHandle& RowHandle, FName StartSection, bool bForBossAttackTest);
	bool PrepareSelectedSkillEntry(const FDataTableRowHandle& Row, FMVSkillEntry& OutEntry);
	bool IsValidSkillActionRowHandle(const FDataTableRowHandle& RowHandle, const TCHAR* Context) const;
	bool IsCurrentAbilityAction(FName ActionTableName, FName ActionRowName) const;
	bool TryStartActionWithAbility(
		FMVSkillEntry& ActionEntry,
		const FDataTableRowHandle& RowHandle,
		FName StartSection = NAME_None,
		bool bForceTransition = false,
		float TransitionBlendOutTime = 0.25f);
	bool IsRSkillGaugeReady() const;
	bool IsCurrentAbilityRSkill() const;
	void AddRSkillGauge(float GainMultiplier);
	void ResetRSkillGauge();

	UFUNCTION()
	void HandleOwnerDeathStarted(const FMVDeathContext& DeathContext);
	bool CanConsumeActionCost(const FMVSkillDataTableColumn* SkillData) const;
	bool IsBasicAttackActionType(EMVCombatActionTypes ActionType) const;
	void ResetExpiredBasicAttackChain(double CurrentTime);
	int32 SelectBasicAttackStage(EMVCombatActionTypes ActionType, const FMVSkillEntry& Entry) const;
	int32 SelectBasicAttackStageMatchingSwing(const FMVSkillEntry& ActionEntry, int32 PreferredStageIndex, bool bWrapAround) const;
	const FMVSkillDataTableColumn* GetBasicAttackSkillDataAtStage(const FMVSkillEntry& ActionEntry, int32 ChainStageIndex) const;
	void UpdateLastBasicAttackSwingEndSide(const FDataTableRowHandle& RowHandle);
	void ClearLastBasicAttackSwingEndSide();
	void ResetOtherBasicAttackChains(EMVCombatActionTypes ExceptActionType);
	void MarkBasicAttackChainStarted(
		FMVSkillEntry& ActionEntry,
		EMVCombatActionTypes ActionType,
		int32 StartedChainStageIndex,
		float CurrentTime);
	bool TryBeginLightOrChargeAttack();
	bool CanEnterChargeAtCurrentStage() const;
	bool TryUpdateLightOrChargeHold(float HeldSeconds);
	bool TryBeginChargePreparation();
	bool TryCommitChargeAttack(bool bReleased);
	bool TryReleaseLightOrCharge(bool bCanceled);
	void ClearPendingDodgeTapAttack();
	bool TryStartPendingDodgeTapAttack();
	void TransitionChargePreparationToLight();
	UMVActionComponent* FindPreparingChargeAction() const;
	void CancelChargePreparation();
	EMVCombatActionTypes ResolveContextualBasicAttackActionType(EMVCombatActionTypes RequestedActionType);
	void MarkContextualBasicAttackStarted(EMVCombatActionTypes StartedActionType);
	void BroadcastCombatActionStarted(
		EMVCombatActionTypes ActionType,
		EMVSkillSlot SkillSlot);
	void UpdateContextualBasicAttackResets();
	EMVCombatActionTypes ResolveDodgeAttackContext(int32& OutDodgeActionInstanceId) const;
	bool IsSprintAttackContext() const;
	bool HasReachedSprintAttackSpeed() const;
	bool IsCurrentAttackHit(const FMVResolvedHitData& HitData) const;
	bool CanApplyOutgoingAttackModifiers(const FMVResolvedHitData& HitData) const;
	bool IsProjectileSourceWeaponEquipped(
	const FMVProjectileExecutionRecord& Record,
	const FMVResolvedHitData& HitData) const;
	const FMVProjectileExecutionRecord* FindProjectileExecution(int32 AttackInstanceId) const;
	void CloseProjectileExecution(int32 AttackInstanceId);
	void HandleTrackedProjectileMiss(const FMVProjectileExecutionRecord& Record);

	UFUNCTION()
	void HandleActionEnded(FName ActionTableName, FName ActionRowName, bool bInterrupted);

public:

	// LightAttack, ChargeAttack, and contextual sprint/dodge attacks
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Logic")
	TMap<EMVCombatActionTypes, FMVSkillEntry>BasicAttackMap;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Logic")
	TMap<EMVSkillSlot, FMVSkillEntry>SkillMap;
	
	/** 장착 무기의 Weapon.Type. 평타·스킬 행 조회 키 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Infomation")
	FGameplayTag CurrentWeaponType;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Character|Infomation")
	float ResetBasicAttackTime = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Sprint", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SprintAttackMinSpeedRatio = 0.9f;

	// 회피 RecoveryEscapeWindow가 열린 뒤 구르기·방향스텝 후속 약공을 허용하는 유예. 초과 시 일반 약공
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "s"))
	float DodgeAttackRecoveryGraceSeconds = 0.08f;

	// 백스텝 후속 약공 유예. 짧은 모션에 맞춰 구르기·방향스텝보다 좁게 둠
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Dodge", meta = (ClampMin = "0.0", Units = "s"))
	float BackstepAttackRecoveryGraceSeconds = 0.04f;

	// 차지 준비 섹션. 원래 속도로 재생되며, 끝까지 누르면 다음 섹션(Attack)으로 이어지는 시점에 차지를 확정한다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Charge")
	FName ChargePreparationSection = TEXT("LeadIn");

	// LeadIn 도중 해제해 Attack으로 점프할 때 몽타주 슬롯 그룹에 요청하는 관성 블렌드 시간. 0이면 요청하지 않는다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Charge", meta = (ClampMin = "0.0", Units = "s"))
	float ChargeEarlyReleaseInertializationTime = 0.2f;

	// 짧게 누름(약공)과 꾹 누름(차지 진입)을 가르는 시간. 이 시간 전에 놓으면 LeadIn 없이 약공이 나간다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Charge", meta = (ClampMin = "0.0", Units = "s"))
	float LightChargeTapThreshold = 0.2f;

	// 꾹 눌러 차지로 진입할 수 있는 마지막 약공 체인 단계. 0=첫 타, 1=1타 뒤, 2=2타 뒤. 이후 단계는 약공만 나간다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Charge", meta = (ClampMin = "0"))
	int32 MaxChargeEntryChainStageIndex = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|R Skill Gauge")
	bool bUseRSkillGauge = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|R Skill Gauge", meta = (ClampMin = "0.01"))
	float RSkillGaugeMax = 100.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat|R Skill Gauge", meta = (ClampMin = "0.0"))
	float RSkillGaugeGainPerHit = 10.0f;

	UPROPERTY(Transient)
	TObjectPtr<UMVAbilityBase> PreviousAbilityInstance;
	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UMVAbilityBase> CurrentAbilityInstance;

	FName CurrentAbilityActionTableName = NAME_None;
	FName CurrentAbilityActionRowName = NAME_None;
	UPROPERTY(Transient)
	FDataTableRowHandle CurrentAbilityRowHandle;
	EMVSkillSlot CurrentPreparedSkillSlot = EMVSkillSlot::NONE;
	int32 CurrentPreparedChainStageIndex = INDEX_NONE;
	uint64 CurrentPreparedSlotRevision = 0;
	uint64 CurrentPreparedSkillUseId = 0;
	bool bCurrentAbilityAwaitingCompletion = false;

	int32 NextAttackInstanceId = 0;
	int32 CurrentAttackInstanceId = INDEX_NONE;
	int32 FollowUpAttackInstanceId = INDEX_NONE;
	uint64 NextSkillSlotRevision = 0;
	uint64 NextSkillUseId = 0;
	uint64 CurrentLifeId = 1;
	uint64 CurrentAttackLifeId = 0;
	uint64 CurrentAttackPassiveActivationId = 0;
	int32 CurrentRefundedAttackInstanceId = INDEX_NONE;

	bool bCurrentAbilityHitConfirmed = false;

private:
	double LastBasicAttackedTime = 0.0;
	TObjectPtr<UMVStatComponent> StatComponent;

	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "Maverick|Combat|Passive Skill", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMVAbilityBase> ActivePassiveAbilityInstance;

	UPROPERTY(Transient, VisibleInstanceOnly, BlueprintReadOnly, Category = "Maverick|Combat|Passive Skill", meta = (AllowPrivateAccess = "true"))
	FDataTableRowHandle ActivePassiveSkillRowHandle;

	uint64 NextPassiveActivationId = 0;
	uint64 ActivePassiveActivationId = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Combat|R Skill Gauge", meta = (AllowPrivateAccess = "true"))
	float CurrentRSkillGauge = 0.0f;

	bool bSprintContextualBasicAttackConsumed = false;
	bool bWasSprintAttackContextActive = false;
	int32 ConsumedDodgeContextActionInstanceId = INDEX_NONE;
	int32 PendingDodgeContextActionInstanceId = INDEX_NONE;
	int32 NotifiedDodgeActionInstanceId = INDEX_NONE;
	EMVDodgeKind NotifiedDodgeKind = EMVDodgeKind::None;
	// 회피 문맥에서 누른 약공 입력의 탭 판정 대기. 탭이면 이 타입으로 실행, 차지 진입·취소·새 누름 시 초기화
	EMVCombatActionTypes PendingDodgeTapActionType = EMVCombatActionTypes::None;
	int32 PendingDodgeTapActionInstanceId = INDEX_NONE;
	EMVAttackSwingSide LastBasicAttackSwingEndSide = EMVAttackSwingSide::Any;
	FMVCombatChargePreparation ChargePreparation;
	EMVCombatLightChargeInputState LightChargeInputState = EMVCombatLightChargeInputState::None;
	// 약공·차지 체인별 다음 단계. 서로 섞여도 유지하고, 다른 기본 공격·체인 만료·맵 초기화 시 0.
	int32 NextLightStageIndex = 0;
	int32 NextChargeStageIndex = 0;
	EMVCombatActionTypes LastBasicAttackActionType = EMVCombatActionTypes::None;

	UPROPERTY(Transient)
	TObjectPtr<UMVProjectileExecutionTracker> ProjectileExecutionTracker;

};
