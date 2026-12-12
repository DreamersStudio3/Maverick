#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "MVAnimNotifyState_MontagePlayRate.generated.h"

/**
 * 몽타주 구간 감속. 타격 프레임 근처에 짧게 깔아 명중 여부와 무관하게 휘두름에 무게감을 준다.
 * 히트스탑(대형 적 명중 시 공격자 시간 정지)과 달리 피격자·월드 시간은 건드리지 않는다.
 *
 * 라이프사이클:
 * 1. NotifyBegin: 이 몽타주의 활성 인스턴스 재생 속도에 PlayRateScale을 곱한다.
 * 2. NotifyEnd: 같은 값으로 나눠 되돌린다. 노티파이 객체는 재생 간 공유되므로 상태를 저장하지 않는다.
 * 몽타주에만 둔다. 시퀀스에 두면 몽타주 인스턴스를 찾지 못해 아무 일도 하지 않는다.
 */
UCLASS(meta=(DisplayName="Montage Play Rate"))
class MAVERICK_API UMVAnimNotifyState_MontagePlayRate : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	/** 구간 동안 몽타주 재생 속도에 곱할 값 */
	UPROPERTY(EditAnywhere, Category="PlayRate", meta=(ClampMin="0.05", ClampMax="1.0"))
	float PlayRateScale = 0.3f;

	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
	virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
};
