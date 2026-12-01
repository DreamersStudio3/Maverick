#pragma once

#include "CoreMinimal.h"
#include "TimerManager.h"
#include "UI/World/MVWorldWidgetBase.h"
#include "MVLockOnPromptWidget.generated.h"

class UImage;
class UOverlay;
class UTextBlock;

/**
 * 로컬 플레이어의 락온 후보 위에 입력 장치별 버튼을 표시
 * 대상 탐색은 기존 락온 핸들러에 위임하고, 락온 중에는 표시를 중단
 */
UCLASS()
class MAVERICK_API UMVLockOnPromptWidget : public UMVWorldWidgetBase
{
	GENERATED_BODY()

public:
	UMVLockOnPromptWidget(const FObjectInitializer& ObjectInitializer);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void RefreshPreviewTarget();
	void HidePrompt();

	void SetPromptStyle(bool bGamepad);

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> PromptBadge;

	UPROPERTY(Transient)
	TObjectPtr<UImage> PromptFrame;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptLabel;

	TWeakObjectPtr<AActor> PreviewTarget;
	FTimerHandle PreviewSearchTimer;
	float PulseElapsed = 0.0f;
	bool bShowingGamepad = false;
};
