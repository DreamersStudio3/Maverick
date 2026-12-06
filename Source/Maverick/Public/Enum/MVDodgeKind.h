#pragma once

#include "CoreMinimal.h"
#include "MVDodgeKind.generated.h"

/** 회피 시작 시점의 입력 문맥으로 정한 회피 종류. 회피 후속 공격 행 선택 키 */
UENUM(BlueprintType)
enum class EMVDodgeKind : uint8
{
	None = 0 UMETA(DisplayName = "None"),
	/** 이동 입력 있음, 락온·조준 아님 */
	Roll = 1 UMETA(DisplayName = "Roll"),
	/** 이동 입력 있음, 락온·조준 중 방향 스텝 */
	DirectionalStep = 2 UMETA(DisplayName = "DirectionalStep"),
	/** 이동 입력 없음 */
	Backstep = 3 UMETA(DisplayName = "Backstep")
};
