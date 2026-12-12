#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "Enum/MVCombatActionTypes.h"
#include "MVWeaponStanceData.generated.h"

class UMVLocomotionStanceData;

/**
 * 한 무기 스탠스의 Basic Attack 시작 Row 모음.
 *
 * 회피 후속 약공은 Roll·Step·Backstep 회피 종류별 1:1 Row. 전용 모션이 없는 스탠스는 같은 Row를 세 슬롯에 지정
 */
USTRUCT(BlueprintType)
struct FMVWeaponBasicAttackMap
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack")
	FDataTableRowHandle LightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack|Dodge")
	FDataTableRowHandle RollLightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack|Dodge")
	FDataTableRowHandle DirectionalStepLightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack|Dodge")
	FDataTableRowHandle BackstepLightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack")
	FDataTableRowHandle SprintLightAttack;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Basic Attack")
	FDataTableRowHandle ChargeAttack;

	const FDataTableRowHandle* Find(EMVCombatActionTypes ActionType) const;
};

/**
 * 무기 하나의 역할별 스탠스(평소·패시브·궁극기 등).
 *
 * 무기 행(FMVWeaponTableRow::Stances)이 역할 태그(Weapon.Stance.*)로 소유하고, UMVWeaponComponent가
 * 장착·스탠스 전환 시 현재 스탠스로 보관한다. 몸 동작(로코모션 시퀀스·회피 슬롯)은 번호로 공유되는
 * 애니메이션 스탠스(UMVLocomotionStanceData)를 참조하고, 평타 세트처럼 무기에 종속된 규칙은 이 에셋에 둔다.
 * 스탠스가 바뀌면 CombatComponent가 BasicAttacks로 평타 맵을 다시 만든다.
 */
UCLASS(BlueprintType)
class MAVERICK_API UMVWeaponStanceData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** 이 스탠스에서 재생할 로코모션 시퀀스·회피 슬롯 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance")
	TObjectPtr<UMVLocomotionStanceData> LocomotionStance;

	/** 이 스탠스에서 쓰는 평타 시작 Row. 해금·장착 없이 그대로 사용 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Stance")
	FMVWeaponBasicAttackMap BasicAttacks;

	/** 행이 비었거나 없는 동작이면 OutRowHandle을 비우고 false */
	bool GetBasicAttackRow(EMVCombatActionTypes ActionType, FDataTableRowHandle& OutRowHandle) const;
};
