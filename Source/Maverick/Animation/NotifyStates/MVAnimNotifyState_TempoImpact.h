#pragma once

#include "Animation/NotifyStates/MVAnimNotifyState_Ability.h"
#include "Combat/Weapon/MVTempoAbility.h"
#include "MVAnimNotifyState_TempoImpact.generated.h"

class USoundCue;

/**
 * Tempo 시퀀스의 타격 구간, 판정 모양, 결과 큐. 재생별 판정 상태는 현재 어빌리티가 소유한다.
 * 구간 시작 프레임에 결과 사운드를 한 번 내고, 구간 동안 새로 들어온 대상에게는 피해만 준다.
 */
UCLASS(meta=(DisplayName="Tempo Impact"))
class MAVERICK_API UMVAnimNotifyState_TempoImpact : public UMVAnimNotifyState_Ability
{
	GENERATED_BODY()
public:
	UMVAnimNotifyState_TempoImpact();
	UPROPERTY(EditAnywhere, Category="Audio")
	TObjectPtr<USoundCue> ImpactCue;
	/** 1타 Rectangle, 2타 Cone, 3타 Circle */
	UPROPERTY(EditAnywhere, Category="Tempo", meta=(ShowOnlyInnerProperties))
	FMVTempoImpactArea Area;
	virtual void NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, float Duration, const FAnimNotifyEventReference& Event) override;
	virtual void NotifyTick(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, float Delta, const FAnimNotifyEventReference& Event) override;
	virtual void NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, const FAnimNotifyEventReference& Event) override;
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Tempo Impact"); }
};
