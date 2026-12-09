// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/MVCharacterBase.h"
#include "Tables/MVMovementActionTableTypes.h"
#include "MVPlayerCharacter.generated.h"

class UMVPlayerDodge;
class UMVPlayerInteractionDetector;
class UMVPlayerConsumable;
class UMVPlayerProgression;
class UMVPlayerSprintCamera;
class UMVPlayerGamepadSkillInput;
class UMVLocomotionStanceData;

/**
 * 로컬 플레이어 캐릭터 런타임 본체.
 *
 * CharacterBase의 공통 이동/스탯/액션/전투 연결 위에 플레이어 입력에 묶인 회피, 회복약, 상호작용 감지,
 * 질주 카메라 랙, 락온 회전 억제 정책을 얹는다. 플레이어 전용 정책은 컴포넌트로 공개하지 않고 이 클래스가 소유한
 * UObject 서브모듈에 위임해 NPC 재사용 가능 컴포넌트와 구분한다.
 *
 * 책임:
 *   - 플레이어 CharacterIndex와 R 스킬 게이지 기본값을 설정한다.
 *   - Dodge, 회복약, InteractionDetector, SprintCamera 서브모듈을 생성하고 BeginPlay/Tick/EndPlay 수명주기를 전달한다.
 *   - 전력질주 스태미너 비용, Exhaustion 차단, 고갈 후 재개 조건의 플레이어 액션 데이터 기준 관리.
 *   - 질주 반전(가속·속도 역방향 진입 ~ 입력 방향 질주 속도 복귀) 동안 소모 정지와 스태미너 회복 허용.
 *   - 플레이어 피격 리액션 핸들러를 공통 피격 이벤트에 연결한다.
 *   - 락온 대상이 있을 때 질주/회피 구간의 pawn rotation extension tick 억제를 관리한다.
 *   - 설정으로 켜고 끄는 플레이어 HP 자동재생, 기본 비활성.
 *   - 무기 애님 레이어가 전달한 현재 스탠스(UMVLocomotionStanceData)를 보관해 회피 행 선택에 제공한다.
 *   - 저장된 플레이어 성장 상태를 현재 StatComponent에 연결한다.
 *   - 플레이어 런타임 소지품을 InventoryComponent에 연결한다.
 *
 * 라이프사이클:
 *   1) 생성자 -> 플레이어 전용 서브모듈과 성장 브리지를 기본 서브오브젝트로 생성한다.
 *   2) BeginPlay/EndPlay -> 서브모듈 초기화와 해제를 브리지한다.
 *   3) Tick -> 공통 캐릭터 갱신 뒤 상호작용 감지, 질주 카메라 랙, 락온 회전 억제 상태를 갱신한다.
 */
UCLASS()
class MAVERICK_API AMVPlayerCharacter : public AMVCharacterBase
{
	GENERATED_BODY()

public:
	AMVPlayerCharacter();
	virtual void Tick(float DeltaTime) override;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Interaction")
	bool TryInteract();

	UFUNCTION(BlueprintCallable, Category = "Maverick|Consumable")
	bool TryUseConsumable();

	UFUNCTION(BlueprintCallable, Category = "Maverick|Interaction")
	bool SelectNextInteractable();

	UFUNCTION(BlueprintCallable, Category = "Maverick|Interaction")
	bool SelectPreviousInteractable();

	void BeginLockOnPawnRotationSuppression();
	void EndLockOnPawnRotationSuppression();

	/** 현재 무기 애님 레이어의 스탠스. 레이어 초기화가 전달하며 스탠스 없는 레이어는 nullptr */
	UFUNCTION(BlueprintCallable, Category = "Maverick|Locomotion|Stance")
	void SetLocomotionStance(UMVLocomotionStanceData* NewStance);

	UFUNCTION(BlueprintPure, Category = "Maverick|Locomotion|Stance")
	UMVLocomotionStanceData* GetLocomotionStance() const { return CurrentLocomotionStance; }

protected:
	virtual void PossessedBy(AController* NewController) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void UpdateRecoverableStats(float DeltaTime) override;
	// TEMP [DodgeBlockTrace]
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit) override;
	void TraceDodgeBlock(const TCHAR* Tag, const AActor* Other, const UPrimitiveComponent* OtherComp, const FVector& Normal) const;
	virtual bool CanRecoverStamina() const override;
	virtual bool CanUseSprint() const override;
	virtual bool ShouldForceWalkGait() const override;

private:
	virtual void BindDamageHandlers() override;
	void OpenInventoryMenu();
	void CacheSprintActionData();
	float CalculateSprintStaminaDrain(float DeltaTime) const;
	float ResolveSprintStaminaCostPerSecond() const;
	float ResolveSprintMinRequiredStamina() const;
	float ResolveSprintResumeStaminaRatio() const;
	const FMVSprintActionRow* FindSprintActionRow() const;
	FName ResolveSprintActionTableName() const;
	FName ResolveSprintActionRowName() const;
	void RefreshLockOnPawnRotationExtension();
	bool ShouldSuppressLockOnPawnRotation() const;
	bool ShouldPauseSprintStaminaDrain() const;
	void UpdateSprintPivotState();

public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerDodge> Dodge;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerInteractionDetector> InteractionDetector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerConsumable> PlayerConsumable;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerProgression> PlayerProgression;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerSprintCamera> SprintCamera;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Instanced, Category = "PlayerCharacter")
	TObjectPtr<UMVPlayerGamepadSkillInput> GamepadSkillInput;

	UPROPERTY(BlueprintReadOnly, Category = "LocomotionData|Stamina")
	uint8 bIsSprintBlockedByStamina : 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LocomotionData|Stamina", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SprintResumeStaminaRatio = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LocomotionData|Sprint|Table")
	FDataTableRowHandle SprintActionRow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LocomotionData|Sprint|Table")
	FName SprintActionTableName = TEXT("Sprint");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LocomotionData|Sprint|Table")
	FName SprintActionRowName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LocomotionData|Sprint|Table", meta = (ClampMin = "1"))
	int32 DefaultSprintRowIndex = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerCharacter|Health")
	bool bEnableHPAutoRegen = false;
	
private:
	bool bHasSprintActionData = false;
	float SprintActionStaminaCost = 20.0f;
	EMVActionResourceCostType SprintActionStaminaCostType = EMVActionResourceCostType::PerSecond;
	float SprintActionMinRequiredStamina = 0.0f;
	float SprintActionRestartStaminaPercent = 70.0f;
	int32 LockOnPawnRotationSuppressionCount = 0;
	bool bIsSprintPivotActive = false;

	UPROPERTY(Transient)
	TObjectPtr<UMVLocomotionStanceData> CurrentLocomotionStance;
};
