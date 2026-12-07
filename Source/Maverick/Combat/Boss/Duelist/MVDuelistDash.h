#pragma once

#include "CoreMinimal.h"
class ACharacter;
class UAnimMontage;

namespace MVDuelistDash
{
	bool HasPath(const ACharacter* Pawn, const AActor* Target, const FVector& End, const FVector* From = nullptr, bool bAllowTargetContact = false);
	bool HasAnimationPath(const ACharacter* Pawn, const AActor* Target, const UAnimMontage* Montage, FVector& End, const FVector* From = nullptr, bool bAllowTargetContact = false);
	uint16 Start(ACharacter* Pawn, const FVector& End, float Duration, FName Name);
}
