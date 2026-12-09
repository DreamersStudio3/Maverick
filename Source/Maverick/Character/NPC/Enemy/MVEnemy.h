// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Character/MVCharacterBase.h"
#include "TimerManager.h"
#include "MVEnemy.generated.h"

class UMVMainHUDWidget;
class UWidgetComponent;
class UMVCombatSpacingComponent;
class AActor;
struct FMVAIDodgeRequest;

/**
 * 적 공통 대상·순찰 경로·피해 이벤트의 캐릭터 브리지
 * 생존 중 메인 보스는 HUD에 연결하고 일반 적은 전투·락온 중 머리 위에 체력을 표시
 * 대상 방향 계산은 C++, 회전 실행·구간 제어는 StateTree Task·Notify 책임
 * 대상과의 최소 간격(결계·공격 루트 모션 제한)은 CombatSpacing 컴포넌트가 유지
 */
UCLASS()
class MAVERICK_API AMVEnemy : public AMVCharacterBase
{
	GENERATED_BODY()
	
public:
	AMVEnemy();
	virtual void BeginPlay() override;

	bool ReceiveAttackNotice(const FMVAIDodgeRequest& Notice);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="AI|Attack Test")
	TObjectPtr<class UDataTable> BossTestAttackTable;
	void HideBoundBossHUD();
	FName GetResetFieldId() const { return ResetFieldId; }
	void SetResetFieldId(FName FieldId) { ResetFieldId = FieldId; }

	/** 공격 대상의 수평 방향, 대상 부재·동일 수평 위치에서는 현재 회전 유지 */
	UFUNCTION(BlueprintPure, Category = "AI|Target")
	FRotator GetTargetRotation() const;

	/**
	 * AIController가 런타임에 지정하는 공격 대상
	 * StateTree·블루프린트에서 읽을 수 있으며, 유효하지 않은 동안 대상 없음 상태
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "AI|Target")
	TObjectPtr<AActor> AttackTarget = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Components")
	TObjectPtr<UMVCombatSpacingComponent> CombatSpacing;

	/** 레벨에 배치한 Spline 경로 Actor, 이동·회전 정책은 Patrol Task 소유 */
	UPROPERTY(EditInstanceOnly, BlueprintReadWrite, Category = "AI|Patrol")
	TObjectPtr<AActor> PatrolPath = nullptr;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Enemy|Event")
	FMVOnDamagedSignature OnEnemyDamaged;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void BindDamageHandlers() override;

	void BindBossHUDToMainHUD();
	void RefreshMonsterHealthBar();
	/** 플레이어 락온, AI·공격 대상이 플레이어, 최근 플레이어 피격 중 하나면 교전 중으로 본다 */
	bool IsEngagedWithPlayer(const APawn* PlayerPawn, bool& bOutLockedOn) const;
	UFUNCTION()
	void HandleEnemyDamaged(const FMVResolvedHitData& HitData);

	FTimerHandle HealthDisplayTimer;
	double LastPlayerHitTime = -1.0;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> MonsterHealthBar;
	TWeakObjectPtr<UMVMainHUDWidget> BoundBossHUD;
	FName ResetFieldId;
};
