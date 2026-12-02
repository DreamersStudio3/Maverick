#include "AI/Controller/MVMannequinBossController.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Kismet/GameplayStatics.h"
#include "StateTree.h"
#if WITH_EDITOR
#include "StateTreeEditingSubsystem.h"
#include "StateTreeCompilerLog.h"
#endif

AMVMannequinBossController::AMVMannequinBossController()
{
	BossTree = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("BossStateTree"));
	BossTree->SetStartLogicAutomatically(false);
}

void AMVMannequinBossController::BeginPlay()
{
	Super::BeginPlay();
	auto* Tree = LoadObject<UStateTree>(nullptr, TEXT("/Game/Characters/NPC/Boss/MannequinBoss/ST_MannequinBoss.ST_MannequinBoss"));
#if WITH_EDITOR
	if (Tree && !Tree->IsReadyToRun())
	{
		FStateTreeCompilerLog Log;
		UStateTreeEditingSubsystem::CompileStateTree(Tree, Log);
	}
#endif
	BossTree->SetStateTree(Tree);
}

void AMVMannequinBossController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const auto* Boss = Cast<AMVMannequinBoss>(GetPawn());
	AActor* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Boss || !Player || !Boss->StatComponent || Boss->StatComponent->IsDead())
	{
		if (TargetActor) SetBossCombatEnabled(false, nullptr);
		if (Boss && Boss->DodgeChance) Boss->DodgeChance->BindThreatTarget(nullptr);
		return;
	}
	const float Distance = Boss->GetDistanceTo(Player);
	if (!TargetActor && Distance <= DetectionDistance && LineOfSightTo(Player))
		SetBossCombatEnabled(true, Player);
	else if (TargetActor && Distance > LoseDistance)
		SetBossCombatEnabled(false, nullptr);
	if (Boss->DodgeChance) Boss->DodgeChance->BindThreatTarget(Boss->AttackTarget);
}
