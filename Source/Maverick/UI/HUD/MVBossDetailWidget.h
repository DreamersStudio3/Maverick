#pragma once

#include "CoreMinimal.h"
#include "UI/Base/MVWidgetBase.h"
#include "MVBossDetailWidget.generated.h"

class UTextBlock;

/** MainHUD가 연결한 보스의 실행 상태와 전투 수치를 표시한다. 연결 해제 시 숨긴다. */
UCLASS(Blueprintable)
class MAVERICK_API UMVBossDetailWidget : public UMVWidgetBase
{
	GENERATED_BODY()
public:
	void SetBoss(AActor* InBoss);
protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
private:
	TWeakObjectPtr<AActor> Boss;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> Details;
};
