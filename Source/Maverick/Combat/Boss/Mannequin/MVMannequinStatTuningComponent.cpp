#include "Combat/Boss/Mannequin/MVMannequinStatTuningComponent.h"
#include "Components/MVStatComponent.h"

void UMVMannequinStatTuningComponent::BeginPlay()
{
	Super::BeginPlay();
	BoundStat = GetOwner()->FindComponentByClass<UMVStatComponent>();
	if (BoundStat.IsValid()) BoundStat->OnBaseStatsReady.AddUniqueDynamic(this, &ThisClass::OnBaseStatsReady);
	ApplySettings();
}

void UMVMannequinStatTuningComponent::ApplySettings()
{
	if (!HasBegunPlay()) return;
	if (auto* Stat = BoundStat.Get())
	{
		const float PreviousMaxHP = Stat->MaxHP;
		const float Ratio = Stat->MaxHP > 0.f ? FMath::Clamp(Stat->CurrentHP / Stat->MaxHP, 0.f, 1.f) : 0.f;
		Stat->SetWalkSpeed(WalkSpeed);
		Stat->SetRunSpeed(RunSpeed);
		Stat->SetSprintSpeed(SprintSpeed);
		Stat->SetAttackPower(AttackPower);
		Stat->SetMaxHP(MaxHP);
		if (PreviousMaxHP != Stat->MaxHP) Stat->SetCurrentHP(Stat->MaxHP * Ratio);
	}
}

void UMVMannequinStatTuningComponent::OnBaseStatsReady(int32 Revision) { ApplySettings(); }

void UMVMannequinStatTuningComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (BoundStat.IsValid()) BoundStat->OnBaseStatsReady.RemoveDynamic(this, &ThisClass::OnBaseStatsReady);
	BoundStat.Reset();
	Super::EndPlay(Reason);
}
