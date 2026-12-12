#pragma once

#include "CoreMinimal.h"
#include "Enum/MVEquipmentEnums.h"
#include "Tables/MVItemTableTypes.h"
#include "MVWeaponTableTypes.generated.h"

class UAnimInstance;
class UObject;
class UMVWeaponStanceData;
/**
 * 무기 아이템의 장착/전투 선택 데이터.
 *
 * 개별 공격과 스킬의 AbilityReference, 대미지, 비용, 체인 정보는 기존
 * FMVSkillDataTableColumn row가 소유한다. 이 row는 현재 장착 무기의 공통 공격력과
 * 무기 종류 태그, 근거리/원거리 실행 유형, 장착 메시, 애님 레이어와 역할별 스탠스 정보를 제공한다.
 */
USTRUCT(BlueprintType)
struct MAVERICK_API FMVWeaponTableRow : public FMVItemTableRow
{
	GENERATED_BODY()

	FMVWeaponTableRow()
	{
		ItemType = EMVItemType::Equipment;
	}

	/** 무기 종류. 스킬맵·스킬 진행·패시브·피니셔 선택의 키 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon", meta = (Categories = "Weapon.Type"))
	FGameplayTag WeaponTypeTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon", meta = (ClampMin = "0.0"))
	float AttackPower = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon", meta = (ClampMin = "0.0"))
	float WeaponPoise = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon")
	EMVWeaponRangeType RangeType = EMVWeaponRangeType::Melee;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Visual", meta = (AllowedClasses = "/Script/Engine.SkeletalMesh,/Script/Engine.StaticMesh"))
	TSoftObjectPtr<UObject> WeaponMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Visual")
	FName AttachSocketName = TEXT("hand_r_socket");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Visual")
	FTransform AttachTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Dual Visual", meta = (AllowedClasses = "/Script/Engine.SkeletalMesh,/Script/Engine.StaticMesh"))
	TSoftObjectPtr<UObject> SecondaryWeaponMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Dual Visual")
	FName SecondaryAttachSocketName = TEXT("hand_l_socket");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Dual Visual")
	FTransform SecondaryAttachTransform = FTransform::Identity;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Trace", meta = (ClampMin = "0.0", Units = "cm"))
	float TraceRadius = 20.0f;

	/** 장착 시 메시에 연결할 애님 레이어 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Animation")
	TSoftClassPtr<UAnimInstance> AnimLayerClass;

	/** 역할 태그별 스탠스. 장착 시 Weapon.Stance.Default 적용 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Item|Weapon|Animation", meta = (Categories = "Weapon.Stance"))
	TMap<FGameplayTag, TSoftObjectPtr<UMVWeaponStanceData>> Stances;
};
