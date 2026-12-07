#pragma once
#include "Components/ActorComponent.h"
#include "MVMannequinStatTuningComponent.generated.h"

class UMVStatComponent;

/** 마네퀸 전용 저작 수치 소유. 기존 공용 스탯 표 로드 이후 공개 Setter로 적용, 재로드 구독은 EndPlay에서 해제 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVMannequinStatTuningComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UPROPERTY(EditAnywhere, Category="Boss|Stats", meta=(ClampMin="0", Units="cm/s")) float WalkSpeed = 200.f;
	UPROPERTY(EditAnywhere, Category="Boss|Stats", meta=(ClampMin="0", Units="cm/s")) float RunSpeed = 500.f;
	UPROPERTY(EditAnywhere, Category="Boss|Stats", meta=(ClampMin="0", Units="cm/s")) float SprintSpeed = 750.f;
	UPROPERTY(EditAnywhere, Category="Boss|Stats", meta=(ClampMin="0")) float AttackPower = 1.f;
	UPROPERTY(EditAnywhere, Category="Boss|Stats", meta=(ClampMin="1")) float MaxHP = 100000.f;
	UFUNCTION(BlueprintCallable, Category="Boss|Stats") void ApplySettings();
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION() void OnBaseStatsReady(int32 Revision);
	TWeakObjectPtr<UMVStatComponent> BoundStat;
};
