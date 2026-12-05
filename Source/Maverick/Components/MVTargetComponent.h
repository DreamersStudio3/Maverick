#pragma once

#include "CoreMinimal.h"
#include "TargetComponent.h"
#include "MVTargetComponent.generated.h"

/**
 * 적 락온 대상. 카메라 FocusPoint를 캡슐 중심 대신 상체 뼈 높이로 지정
 *
 * FocusBoneCandidates 중 메시에 있는 첫 뼈의 기준 포즈 위치 사용, 모두 없으면 액터 중심
 * 기준 포즈를 쓰므로 공격 애니메이션의 상체 흔들림이 카메라에 전달되지 않음
 * 캡처 판정·소켓 목록·위젯 위치는 부모 UTargetComponent 동작 유지
 */
UCLASS(ClassGroup = LockOnTarget, meta = (BlueprintSpawnableComponent))
class MAVERICK_API UMVTargetComponent : public UTargetComponent
{
	GENERATED_BODY()

public:
	UMVTargetComponent();

	/** 락온 카메라가 바라볼 뼈 후보. 앞에서부터 메시에 존재하는 첫 뼈 사용 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Focus Point")
	TArray<FName> FocusBoneCandidates = { TEXT("spine_02"), TEXT("spine_01"), TEXT("pelvis") };

protected:
	virtual FVector GetCustomFocusPoint_Implementation(const ULockOnTargetComponent* Instigator) const override;
};
