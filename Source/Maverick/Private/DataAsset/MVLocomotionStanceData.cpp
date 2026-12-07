#include "DataAsset/MVLocomotionStanceData.h"

const FMVDodgeActionRowHandle* FMVStanceDodgeSet::FindSlot(
	const bool bHasMovementInput,
	const bool bUsesStep,
	const ELocomotionDirection StepDirection) const
{
	if (!bHasMovementInput)
	{
		return &Backstep;
	}

	if (!bUsesStep)
	{
		return &Roll;
	}

	switch (StepDirection)
	{
	case ELocomotionDirection::F:
		return &StepF;
	case ELocomotionDirection::B:
		return &StepB;
	case ELocomotionDirection::L:
		return &StepL;
	case ELocomotionDirection::R:
		return &StepR;
	default:
		return nullptr;
	}
}
