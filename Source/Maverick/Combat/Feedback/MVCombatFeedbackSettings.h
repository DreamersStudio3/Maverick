#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MVCombatFeedbackSettings.generated.h"

class UMVCombatFeedbackDefinition;

/**
 * 전투 피드백 정의 데이터 애셋 참조 설정.
 *
 * 프로젝트 설정에서 정의 애셋을 지정하며 런타임 상태는 소유하지 않는다.
 * UMVCombatFeedbackSubsystem이 게임 월드 초기화 때 이 참조를 로드한다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Maverick Combat Feedback Settings"))
class MAVERICK_API UMVCombatFeedbackSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Definition")
	TSoftObjectPtr<UMVCombatFeedbackDefinition> DefinitionAsset;
};
