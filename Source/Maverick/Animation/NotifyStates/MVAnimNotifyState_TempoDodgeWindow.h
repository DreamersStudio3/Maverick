#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "MVAnimNotifyState_TempoDodgeWindow.generated.h"

/**
 * Tempo 시전 중 회피(몸만 이동) 허용 구간 표시용 노티파이 스테이트.
 * 자체 동작은 없고, UMVTempoAbility가 액션 시작 시 몽타주에서 이 구간을 읽어 회피 입력을 받을지 판단한다.
 */
UCLASS(meta = (DisplayName = "Tempo Dodge Window"))
class MAVERICK_API UMVAnimNotifyState_TempoDodgeWindow : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual FString GetNotifyName_Implementation() const override { return TEXT("Tempo Dodge Window"); }
};
