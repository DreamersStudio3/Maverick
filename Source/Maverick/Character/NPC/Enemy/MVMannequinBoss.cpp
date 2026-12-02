#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinAttackRangeComponent.h"

AMVMannequinBoss::AMVMannequinBoss()
{
	BossLocomotion = CreateDefaultSubobject<UMVMannequinLocomotionComponent>(TEXT("BossLocomotion"));
	DodgeChance = CreateDefaultSubobject<UMVMannequinDodgeChanceComponent>(TEXT("DodgeChance"));
	AttackRangeDisplay = CreateDefaultSubobject<UMVMannequinAttackRangeComponent>(TEXT("AttackRangeDisplay"));
}

bool AMVMannequinBoss::ShouldForceWalkGait() const
{
	return BossLocomotion && BossLocomotion->ShouldWalk();
}
