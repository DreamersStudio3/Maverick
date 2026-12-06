#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinAttackRangeComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinStrafeComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinStatTuningComponent.h"

AMVMannequinBoss::AMVMannequinBoss()
{
	BossLocomotion = CreateDefaultSubobject<UMVMannequinLocomotionComponent>(TEXT("BossLocomotion"));
	DodgeChance = CreateDefaultSubobject<UMVMannequinDodgeChanceComponent>(TEXT("DodgeChance"));
	AttackRangeDisplay = CreateDefaultSubobject<UMVMannequinAttackRangeComponent>(TEXT("AttackRangeDisplay"));
	StrafeMovement = CreateDefaultSubobject<UMVMannequinStrafeComponent>(TEXT("StrafeMovement"));
	StatTuning = CreateDefaultSubobject<UMVMannequinStatTuningComponent>(TEXT("StatTuning"));
}

bool AMVMannequinBoss::ShouldForceWalkGait() const
{
	return BossLocomotion && BossLocomotion->ShouldWalk();
}
