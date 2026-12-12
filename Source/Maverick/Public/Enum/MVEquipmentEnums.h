#pragma once

#include "CoreMinimal.h"
#include "MVEquipmentEnums.generated.h"

UENUM(BlueprintType)
enum class EMVWeaponRangeType : uint8
{
	Melee UMETA(DisplayName = "Melee"),
	Ranged UMETA(DisplayName = "Ranged")
};
