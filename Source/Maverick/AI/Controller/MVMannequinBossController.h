#pragma once
#include "AI/Controller/MVAIController.h"
#include "MVMannequinBossController.generated.h"
class UStateTreeAIComponent;

/** 플레이어 애니메이션 보스의 인지와 전용 StateTree 시작·중단을 담당한다. */
UCLASS(Config=Game, DefaultConfig)
class MAVERICK_API AMVMannequinBossController : public AMVAIController
{
	GENERATED_BODY()
public:
	AMVMannequinBossController();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	UPROPERTY(Config, EditDefaultsOnly, Category="Boss|Sensing", meta=(ClampMin="0", Units="cm")) float DetectionDistance = 1200.f;
	UPROPERTY(Config, EditDefaultsOnly, Category="Boss|Sensing", meta=(ClampMin="0", Units="cm")) float LoseDistance = 1800.f;
private:
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStateTreeAIComponent> BossTree;
};
