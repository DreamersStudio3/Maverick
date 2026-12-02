#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MVDuelistApproachComponent.generated.h"

class ACharacter;
class UAnimMontage;
class UAnimInstance;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/** 두 구간 접근 대시와 재사용 시각 소유. StateTree가 시작·중단하며 보스 설정에 따라 몽타주 루트 모션 또는 거리 기반 이동 사용 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVDuelistApproachComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UMVDuelistApproachComponent();

	UPROPERTY(EditDefaultsOnly, Category="Approach|Visual") TObjectPtr<UMaterialInterface> DashMaterial;
	UPROPERTY(EditAnywhere, Category="Approach|Visual", meta=(HideAlphaChannel)) FLinearColor DashColor = FLinearColor(8.f, 2.f, 0.25f);
	UPROPERTY(EditDefaultsOnly, Category="Approach|Animation") TObjectPtr<UAnimMontage> DashForwardMontage;
	UPROPERTY(EditDefaultsOnly, Category="Approach|Animation") TObjectPtr<UAnimMontage> DashLeftMontage;
	UPROPERTY(EditDefaultsOnly, Category="Approach|Animation") TObjectPtr<UAnimMontage> DashRightMontage;
	UPROPERTY(EditDefaultsOnly, Category="Approach|Animation") bool bUseAnimationRootMotion = false;
	UPROPERTY(EditAnywhere, Category="Approach|Animation", meta=(ClampMin="0.1", EditCondition="bUseAnimationRootMotion")) float DashPlayRate = 1.f;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="1", Units="cm")) float AttackRange = 300.f;
	UPROPERTY(EditDefaultsOnly, Category="Approach") bool bUseAttackRangeForDash = false;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="0", Units="cm", EditCondition="!bUseAttackRangeForDash", EditConditionHides, ToolTip="이 거리 안으로 접근하면 대시 가능. AttackRange보다 크게 설정. 0이면 기존 StopRange와 MaxTravel 조합 사용"))
	float DashStartDistance = 0.f;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="1", Units="cm", EditCondition="!bUseAttackRangeForDash && DashStartDistance <= 0", EditConditionHides)) float StopRange = 230.f;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="1", Units="cm", EditCondition="!bUseAttackRangeForDash && DashStartDistance <= 0", EditConditionHides)) float MaxTravel = 300.f;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="0.01", Units="s", EditCondition="!bUseAnimationRootMotion", EditConditionHides)) float Duration = 0.30f;
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="0", Units="s")) float Cooldown = 2.f;

	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="1", Units="deg/s")) float TurnRate = 360.f;

	UPROPERTY(EditAnywhere, Category="Approach|Pattern", meta=(ClampMin="0")) float LeftWeight = 30.f;
	UPROPERTY(EditAnywhere, Category="Approach|Pattern", meta=(ClampMin="0")) float RightWeight = 30.f;
	UPROPERTY(EditAnywhere, Category="Approach|Pattern", meta=(ClampMin="0")) float ForwardWeight = 40.f;
	UPROPERTY(EditAnywhere, Category="Approach|Pattern", meta=(ClampMin="0", Units="cm", EditCondition="!bUseAnimationRootMotion", EditConditionHides)) float SideDistance = 100.f;
	UPROPERTY(EditAnywhere, Category="Approach|Pattern", meta=(ClampMin="1", Units="cm", EditCondition="!bUseAnimationRootMotion", EditConditionHides)) float ForwardDistance = 100.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Approach|Pattern") FString CurrentPattern;
	bool AdvanceApproach();
	UPROPERTY(EditAnywhere, Category="Approach", meta=(ClampMin="0", ClampMax="100", Units="%")) float ApproachChance = 50.f;
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category="Approach") bool bDashChosenForChase = false;
	void BeginChase();
	bool TurnTowards(const AActor* Target, float DeltaSeconds) const;
	bool IsInAttackRange(const AActor* Target) const;
	bool FindDestination(const AActor* Target, FVector& OutDestination) const;
	bool StartApproach(AActor* Target);
	bool IsMoving() const;
	bool CanContinue(const AActor* Target) const;
	void StopApproach();
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	bool PlayDashMontage(UAnimMontage* Montage);
	void StopDashMontage();
	UPROPERTY(Transient) TObjectPtr<UAnimMontage> PlayingDashMontage;
	TWeakObjectPtr<UAnimInstance> RootMotionAnimation;
	uint8 PreviousRootMotionMode = 0;
	UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> DashFlash;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInterface>> PreviousMaterials;
	bool HasPatternPath(const AActor* Target, FVector& End, int32 Pattern, FVector& Waypoint) const;
	FVector FinalDestination;
	TWeakObjectPtr<AActor> ApproachTarget;
	bool bFirstLeg = false;
	bool bFirstLegIsLeft = false;
	uint16 MotionId = 0;
	double NextReadyTime = 0;
};
