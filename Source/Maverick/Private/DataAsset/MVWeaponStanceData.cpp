#include "DataAsset/MVWeaponStanceData.h"

const FDataTableRowHandle* FMVWeaponBasicAttackMap::Find(const EMVCombatActionTypes ActionType) const
{
	switch (ActionType)
	{
	case EMVCombatActionTypes::LightAttack:
		return &LightAttack;
	case EMVCombatActionTypes::RollLightAttack:
		return &RollLightAttack;
	case EMVCombatActionTypes::DirectionalStepLightAttack:
		return &DirectionalStepLightAttack;
	case EMVCombatActionTypes::BackstepLightAttack:
		return &BackstepLightAttack;
	case EMVCombatActionTypes::SprintLightAttack:
		return &SprintLightAttack;
	case EMVCombatActionTypes::ChargeAttack:
		return &ChargeAttack;
	default:
		return nullptr;
	}
}

bool UMVWeaponStanceData::GetBasicAttackRow(
	const EMVCombatActionTypes ActionType,
	FDataTableRowHandle& OutRowHandle) const
{
	const FDataTableRowHandle* RowHandle = BasicAttacks.Find(ActionType);
	if (!RowHandle || !RowHandle->DataTable || RowHandle->RowName.IsNone())
	{
		OutRowHandle = FDataTableRowHandle();
		return false;
	}

	OutRowHandle = *RowHandle;
	return true;
}
