#pragma once

#include "Combat/Boss/Duelist/MVDuelistDodgeChanceComponent.h"
#include "MVMannequinDodgeChanceComponent.generated.h"

class UMVActionComponent;

/**
 * 마네퀸의 회피 가능 상태 검사와 대상 플레이어의 공격 시작 감지 소유
 * Controller가 대상 교체 시 구독 갱신, EndPlay에서 구독 해제
 * 몽타주·시퀀스에 기존 공격 예고 Notify가 있으면 해당 경로 사용, 없으면 액션 시작당 한 번 기존 Enemy 알림 전달
 * 확률·피격 증가·후방 이동·초기화는 부모 컴포넌트와 기존 StateTree Dodge Task 재사용
 */
UCLASS(ClassGroup=(Maverick), meta=(BlueprintSpawnableComponent))
class MAVERICK_API UMVMannequinDodgeChanceComponent : public UMVDuelistDodgeChanceComponent
{
	GENERATED_BODY()
public:
	UMVMannequinDodgeChanceComponent();
	virtual bool ShouldEvade(AActor* Attacker) override;
	void BindThreatTarget(AActor* Target);
	UPROPERTY(EditAnywhere, Category="Dodge|Sensing", meta=(ClampMin="0", Units="cm"))
	float AttackNoticeRange = 400.f;
protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION() void OnThreatActionStarted(FName TableName, FName RowName);
	TWeakObjectPtr<UMVActionComponent> ThreatAction;
};
