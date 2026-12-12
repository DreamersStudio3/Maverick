#pragma once

#include "Combat/Common/MVAbilityBase.h"
#include "Interface/MVActionInputHandlerInterface.h"
#include "TimerManager.h"
#include "MVTempoAbility.generated.h"

class UAnimInstance;
class UAnimMontage;
class UMVInputManagerComponent;
class USoundCue;
class UAnimNotifyState;

/** Tempo 한 타의 판정 모양. 1타 직사각형, 2타 원뿔, 3타 원형. */
UENUM(BlueprintType)
enum class EMVTempoImpactShape : uint8
{
	Rectangle,
	Cone,
	Circle,
};

/** 시작 자세 기준 판정 영역. 직사각형·원뿔은 끝단 SweetDepth, 원형은 중심 SweetRadius가 스윗스팟이다. */
USTRUCT(BlueprintType)
struct MAVERICK_API FMVTempoImpactArea
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Tempo")
	EMVTempoImpactShape Shape = EMVTempoImpactShape::Rectangle;

	/** 직사각형 길이, 원뿔 반지름 */
	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "1", Units = "cm",
		EditCondition = "Shape != EMVTempoImpactShape::Circle", EditConditionHides))
	float Length = 600.f;

	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "1", Units = "cm",
		EditCondition = "Shape == EMVTempoImpactShape::Rectangle", EditConditionHides))
	float Width = 200.f;

	/** 원뿔 전체 각도 */
	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "1", ClampMax = "180", Units = "deg",
		EditCondition = "Shape == EMVTempoImpactShape::Cone", EditConditionHides))
	float ConeAngle = 70.f;

	/** 끝에서부터 스윗스팟 깊이 */
	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "Shape != EMVTempoImpactShape::Circle", EditConditionHides))
	float SweetDepth = 200.f;

	/** 캐릭터에서 원 중심까지 전방 거리 */
	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (Units = "cm",
		EditCondition = "Shape == EMVTempoImpactShape::Circle", EditConditionHides))
	float CircleOffset = 300.f;

	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "1", Units = "cm",
		EditCondition = "Shape == EMVTempoImpactShape::Circle", EditConditionHides))
	float CircleRadius = 300.f;

	UPROPERTY(EditAnywhere, Category = "Tempo", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "Shape == EMVTempoImpactShape::Circle", EditConditionHides))
	float SweetRadius = 120.f;
};

/**
 * Tempo 한 타의 고정 영역 판정과 결과 사운드.
 * 판정 구간 첫 프레임에 결과(스윗스팟/일반/헛스윙)를 정해 사운드를 한 번만 낸다. 이후 틱은 새로 들어온 대상에게 피해만 준다.
 * 액션 시작 시 몽타주 루트 모션 이동을 끄고, 시전 위치·방향을 고정하며, 몽타주의 RecoveryEscapeWindow를 EscapeWindowLeadTime만큼 먼저 연다.
 * 락온 중에는 첫 판정 전까지 고정 방향을 LockOnAimTurnRate로 락온 대상 쪽으로 돌린 뒤 고정한다.
 * DodgeWindowNotifyClass 노티파이 구간 안의 회피 입력은 일반 회피와 같은 row로 스태미나·무적을 적용하고
 * DodgeDistance만큼 등속으로 몸만 옮긴다. Tempo 몽타주는 끊기지 않는다.
 */
UCLASS(Blueprintable)
class MAVERICK_API UMVTempoAbility : public UMVAbilityBase, public IMVActionInputHandlerInterface
{
	GENERATED_BODY()
public:
	virtual void StartAbility_Implementation(int32 AbilityIndex) override;

	/** 판정 구간 첫 프레임. 결과 사운드를 즉시 한 번 재생한다. */
	void BeginImpact(const FMVTempoImpactArea& Area, USoundCue* Cue);
	/** 판정 구간 나머지 프레임. 사운드 없이 새 대상에게만 피해를 준다. */
	void TickImpact(const FMVTempoImpactArea& Area);

	/** 액션 몽타주가 재생된 직후 CombatComponent가 호출한다. */
	void HandleActionStarted(UAnimMontage* Montage);

	/** 락온 중 첫 판정 전까지 시전 방향을 대상 쪽으로 돌린다. 카메라 갱신 전 CombatComponent Tick에서 호출한다. */
	void TickLockOnCastAim(float DeltaSeconds);

	/** 몽타주의 전진 루트 모션을 버리고 제자리에서 재생한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo")
	bool bPlayInPlace = true;

	/** 시전 중 입력 이동과 회전을 막고 시전 시점 방향을 유지한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo")
	bool bLockCastTransform = true;

	/** 락온 중 첫 판정 전까지 고정 방향을 락온 대상 쪽으로 돌리는 초당 각도. 0이면 시전 시점 방향 유지 */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo", meta = (ClampMin = "0", Units = "deg", EditCondition = "bLockCastTransform"))
	float LockOnAimTurnRate = 720.f;

	/** 시전 중 회피 입력으로 몸만 옮기는 이동을 허용한다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Dodge")
	bool bAllowDodgeDuringCast = true;

	/** 시전 중 회피로 밀려나는 거리 */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Dodge", meta = (ClampMin = "0", Units = "cm",
		EditCondition = "bAllowDodgeDuringCast"))
	float DodgeDistance = 200.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Dodge", meta = (ClampMin = "0.01", Units = "s",
		EditCondition = "bAllowDodgeDuringCast"))
	float DodgeDuration = 0.2f;

	/** 이 노티파이 스테이트가 걸린 구간에서만 시전 중 회피를 받는다. 몽타주에 없으면 시전 중 회피를 받지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Dodge", meta = (EditCondition = "bAllowDodgeDuringCast"))
	TSubclassOf<UAnimNotifyState> DodgeWindowNotifyClass;

	UMVTempoAbility();

	virtual bool TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput) override;

	/** 연계 단계가 끝난 뒤 다음 단계를 이어 쓸 수 있는 시간. 이 안에 안 쓰면 연계가 끊기고 쿨다운이 돈다. 연계 첫 단계 어빌리티 값을 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Chain", meta = (ClampMin = "0", Units = "s"))
	float ChainStageWindow = 3.f;

	/** 연계 전체 쿨다운. 첫 단계 시작부터 센다. 중간에 끊겨도, 끝까지 써도 첫 단계 시작 + 이 시간에 다시 쓸 수 있다. 연계 첫 단계 어빌리티 값을 쓴다. */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo|Chain", meta = (ClampMin = "0", Units = "s"))
	float ChainCooldown = 8.f;

	/** 몽타주에 잡힌 RecoveryEscapeWindow를 몽타주 시간 기준으로 이만큼 먼저 연다. 0이면 노티파이 그대로 */
	UPROPERTY(EditDefaultsOnly, Category = "Tempo", meta = (ClampMin = "0", Units = "s"))
	float EscapeWindowLeadTime = 0.1f;

private:
	enum class EZone : uint8 { None, Normal, Sweet };

	void CheckImpact(const FMVTempoImpactArea& Area, USoundCue* Cue, bool bPlayResultSound);
	EZone ClassifyPoint(const FMVTempoImpactArea& Area, const FVector& Point, float Radius) const;
	FVector GetAreaCenter(const FMVTempoImpactArea& Area) const;
	FVector GetMissSoundLocation(const FMVTempoImpactArea& Area) const;
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	void DrawArea(UWorld& World, const FMVTempoImpactArea& Area, float Height) const;
#endif

	void TickCast();
	void StopCast();
	void StopEarlyEscapeWindow();

	FVector Origin = FVector::ZeroVector;
	FQuat Facing = FQuat::Identity;
	TSet<TWeakObjectPtr<AActor>> HitActors;

	TWeakObjectPtr<UAnimInstance> CastAnimInstance;
	TWeakObjectPtr<UMVInputManagerComponent> CastInputManager;
	int32 CastMontageInstanceId = INDEX_NONE;
	FRotator CastRotation = FRotator::ZeroRotator;
	/** 시전 시작부터 첫 BeginImpact 전까지 락온 조준 회전을 허용한다. */
	bool bLockOnAimOpen = false;
	bool bCastDodgeUsed = false;
	bool bEscapeScheduled = false;
	float EscapeOpenPosition = 0.f;
	float EscapeNotifyPosition = 0.f;
	float EscapeNotifyEndPosition = 0.f;
	bool bEscapeOpenedEarly = false;
	FTimerHandle CastTickTimer;

	/** 몽타주 시간 기준 시전 중 회피 허용 구간 (시작, 끝) */
	TArray<FVector2f> DodgeWindows;
};
