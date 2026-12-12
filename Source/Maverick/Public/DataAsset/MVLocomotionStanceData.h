#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Enum/CharacterLocomotionEnums.h"
#include "Tables/MVMovementActionTableTypes.h"
#include "MVLocomotionStanceData.generated.h"

/**
 * 스탠스별 회피 행 슬롯.
 *
 * 각 슬롯은 DT_Dodge_Player 행을 가리키며 몽타주·스태미너 비용·중단 규칙은 행이 소유한다.
 * 비어 있는 슬롯은 UMVPlayerDodge가 Chooser·기본 스탠스(S000) 행으로 대체한다.
 */
USTRUCT(BlueprintType)
struct MAVERICK_API FMVStanceDodgeSet
{
	GENERATED_BODY()

	/** 이동 입력 없는 회피 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle Backstep;

	/** 이동 입력이 있고 락온·조준이 아닌 회피 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle Roll;

	/** 락온·조준 중 방향 스텝. 대각 입력은 UMVPlayerDodge가 F/B로 정리한 방향 사용 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle StepF;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle StepB;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle StepL;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVDodgeActionRowHandle StepR;

	/** 입력 문맥에 맞는 슬롯. 방향 스텝은 F/B/L/R 외 방향이면 nullptr */
	const FMVDodgeActionRowHandle* FindSlot(bool bHasMovementInput, bool bUsesStep, ELocomotionDirection StepDirection) const;
};

/**
 * 애니메이션 스탠스 데이터의 C++ 기반 클래스.
 *
 * 번호로 구분되는 애니메이션 스탠스로 여러 무기 스탠스(UMVWeaponStanceData)가 공유한다.
 * 로코모션 시퀀스 필드는 BP 자식 PDA_LocomotionStance가 BP 구조체로 소유하고, 게임플레이가 읽어야 하는
 * 스탠스 규칙(회피 슬롯)만 이 클래스가 소유한다. 현재 스탠스는 UMVWeaponComponent가 보관한다.
 */
UCLASS(Abstract, BlueprintType)
class MAVERICK_API UMVLocomotionStanceData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance|Dodge")
	FMVStanceDodgeSet Dodge;
};
