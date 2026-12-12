#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraTypes.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "MVCombatFeedbackTypes.generated.h"

class AMVCharacterBase;
class UCameraShakeBase;
class UForceFeedbackEffect;
class UMaterialInterface;
class UNiagaraSystem;

/**
 * 피드백 태그 하나에 대응하는 카메라 셰이크, 히트스탑, 명중 VFX, 피격자 플래시, 화면 플래시, 진동.
 *
 * - 셰이크: 로컬 플레이어가 공격자·피격자면 감쇠 없이 ShakeScale 그대로, 그 외에는 로컬 폰과 발생 지점 거리로
 *   InnerRadius 안 1배, OuterRadius 밖 미재생, 사이 구간은 (1 - 정규화 거리)^DistanceFalloffExponent
 * - Priority: 같은 틱에 모인 셰이크 요청 중 가장 큰 값 하나만 재생, 같으면 최종 Scale이 큰 쪽
 * - 히트스탑: 로컬 플레이어가 공격자이고 피격자가 대형 클래스 목록에 속할 때만 공격자에게 적용, Duration 0이면 미적용
 * - 명중 VFX: 명중 지점에 타격 방향을 바라보게 1회 생성, 애셋이 비면 미적용
 * - 피격자 플래시: 피격자 메시 오버레이 머티리얼을 Duration 동안 교체, 머티리얼이 비면 미적용
 * - 화면 플래시·진동: 이 프로파일로 로컬 플레이어가 때렸을 때(Feedback.PlayerHit는 맞았을 때)만, Alpha 0·애셋 없음이면 미적용
 */
USTRUCT(BlueprintType)
struct MAVERICK_API FMVCombatFeedbackProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake")
	TSubclassOf<UCameraShakeBase> CameraShake;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake", meta = (ClampMin = "0.0"))
	float ShakeScale = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake")
	ECameraShakePlaySpace ShakePlaySpace = ECameraShakePlaySpace::CameraLocal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake")
	int32 Priority = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake|Distance", meta = (ClampMin = "0.0", Units = "cm"))
	float InnerRadius = 300.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake|Distance", meta = (ClampMin = "0.0", Units = "cm"))
	float OuterRadius = 1200.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera Shake|Distance", meta = (ClampMin = "0.01"))
	float DistanceFalloffExponent = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Stop", meta = (ClampMin = "0.0", Units = "s"))
	float LargeVictimHitStopDuration = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit Stop", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LargeVictimHitStopDilation = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Impact")
	FVector ImpactEffectScale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Victim Flash")
	TObjectPtr<UMaterialInterface> VictimFlashMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Victim Flash", meta = (ClampMin = "0.0", Units = "s"))
	float VictimFlashDuration = 0.1f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen Flash")
	FLinearColor ScreenFlashColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen Flash", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ScreenFlashAlpha = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Screen Flash", meta = (ClampMin = "0.0", Units = "s"))
	float ScreenFlashDuration = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Force Feedback")
	TObjectPtr<UForceFeedbackEffect> ForceFeedback;
};

/**
 * 전투 피드백 태그별 프로파일과 히트스탑 대상 체급 정의.
 *
 * UMVCombatFeedbackSettings가 참조하고 UMVCombatFeedbackSubsystem이 월드 초기화 때 로드한다.
 * 런타임 상태는 소유하지 않는다. LargeCharacterClasses는 피격자 클래스 또는 그 부모 클래스와 경로로 비교하며 로드하지 않는다.
 */
UCLASS(BlueprintType)
class MAVERICK_API UMVCombatFeedbackDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Profile", meta = (Categories = "Feedback"))
	TMap<FGameplayTag, FMVCombatFeedbackProfile> Profiles;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Stop")
	TArray<TSoftClassPtr<AMVCharacterBase>> LargeCharacterClasses;
};
