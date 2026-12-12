#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"
#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "Templates/SubclassOf.h"
#include "MVCombatFeedbackSubsystem.generated.h"

class AActor;
class APawn;
class UCameraShakeBase;
class UMaterialInterface;
class UMeshComponent;
class UMVCombatFeedbackDefinition;
struct FMVCombatFeedbackProfile;
struct FMVResolvedHitData;

/**
 * 확정된 타격을 카메라 셰이크·히트스탑·명중 VFX·피격자 플래시·화면 플래시·진동으로 변환하는 게임 월드 서브시스템.
 *
 * 책임:
 *   - UMVHitResolverSubsystem::OnHitResolved를 구독해 AttackCollision 타격만 처리한다. 방어 차단과 DirectDamage는 무시한다.
 *   - 타격의 FeedbackTag로 프로파일을 찾고, 비어 있으면 PoiseBreak·HitReactionType으로 Feedback.Hit.Heavy/Light를 고른다.
 *     로컬 플레이어가 피격자면 Feedback.PlayerHit 요청을 추가한다.
 *   - 셰이크 요청은 다음 틱에 Priority가 가장 큰 1개만 로컬 PlayerController로 재생한다.
 *   - 히트스탑은 피격자가 대형 클래스 목록에 속할 때 로컬 플레이어 공격자에게만 적용하며, 액터 CustomTimeDilation의 유일한 소유자로서 복구까지 관리한다.
 *   - 명중 VFX는 프로파일 애셋을 명중 지점에 1회 생성하고 수명은 Niagara 자동 파괴에 맡긴다.
 *   - 피격자 플래시는 피격자 메시 오버레이 머티리얼을 잠시 바꾸고 원래 값으로 되돌린다. 화면 플래시·진동은 로컬 플레이어가 관여한 프로파일만 재생한다.
 *
 * 소유하지 않는 것: 타격 판정과 피해 계산(HitResolver), 공격별 태그 지정(스킬 row·Ability 기본값).
 *
 * 라이프사이클:
 *   1) Initialize: HitResolver 의존 초기화, 정의 애셋 로드, OnHitResolved 구독.
 *   2) HandleHitResolved: 셰이크 대기열 갱신, 히트스탑·명중 VFX·피격자 플래시 시작, 로컬 화면 플래시·진동 재생.
 *   3) Deinitialize: 구독 해제, 대기 셰이크 폐기, 진행 중 히트스탑 CustomTimeDilation 1.0·플래시 오버레이 복구.
 */
UCLASS()
class MAVERICK_API UMVCombatFeedbackSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(EWorldType::Type WorldType) const override;

private:
	struct FMVPendingCameraShake
	{
		TSubclassOf<UCameraShakeBase> CameraShake;
		float Scale = 0.0f;
		ECameraShakePlaySpace PlaySpace = ECameraShakePlaySpace::CameraLocal;
		int32 Priority = 0;
		bool bValid = false;
	};

	struct FMVVictimFlash
	{
		TWeakObjectPtr<UMaterialInterface> PreviousOverlay;
		FTimerHandle TimerHandle;
	};

	UFUNCTION()
	void HandleHitResolved(const FMVResolvedHitData& HitData);

	FGameplayTag ResolveAttackFeedbackTag(const FMVResolvedHitData& HitData) const;
	const FMVCombatFeedbackProfile* FindProfile(const FGameplayTag& FeedbackTag) const;
	bool IsLargeVictim(const FMVResolvedHitData& HitData) const;

	void QueueCameraShake(const FMVCombatFeedbackProfile& Profile, const FVector& SourceLocation, bool bLocalPlayerInvolved);
	float ResolveDistanceAttenuation(const FMVCombatFeedbackProfile& Profile, const FVector& SourceLocation) const;
	void FlushPendingCameraShake();

	void StartHitStop(AActor* Target, float Duration, float Dilation);
	void FinishHitStop(TWeakObjectPtr<AActor> Target);

	void SpawnImpactEffect(const FMVCombatFeedbackProfile& Profile, const FMVResolvedHitData& HitData, const FVector& Location) const;
	void StartVictimFlash(const FMVCombatFeedbackProfile& Profile, AActor* Victim);
	void FinishVictimFlash(TWeakObjectPtr<UMeshComponent> Mesh);
	void PlayLocalPresentation(const FMVCombatFeedbackProfile& Profile) const;

	UPROPERTY(Transient)
	TObjectPtr<const UMVCombatFeedbackDefinition> Definition;

	FMVPendingCameraShake PendingCameraShake;
	FTimerHandle PendingCameraShakeTimerHandle;
	TMap<TWeakObjectPtr<AActor>, FTimerHandle> HitStopTimerHandles;
	TMap<TWeakObjectPtr<UMeshComponent>, FMVVictimFlash> VictimFlashes;
};
