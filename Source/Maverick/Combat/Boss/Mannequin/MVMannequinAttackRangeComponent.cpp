#include "Combat/Boss/Mannequin/MVMannequinAttackRangeComponent.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"

UMVMannequinAttackRangeComponent::UMVMannequinAttackRangeComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
	bTickInEditor = true;
}

float UMVMannequinAttackRangeComponent::GetAttackRange() const
{
	const auto* Approach = GetOwner() ? GetOwner()->FindComponentByClass<UMVDuelistApproachComponent>() : nullptr;
	return Approach ? FMath::Max(0.f, Approach->AttackRange) : 0.f;
}

bool UMVMannequinAttackRangeComponent::IsTargetInRange() const
{
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	const auto* Approach = Enemy ? Enemy->FindComponentByClass<UMVDuelistApproachComponent>() : nullptr;
	return Approach && Approach->IsInAttackRange(Enemy->AttackTarget);
}

float UMVMannequinAttackRangeComponent::GetWalkRange() const
{
	const auto* Locomotion = GetOwner() ? GetOwner()->FindComponentByClass<UMVMannequinLocomotionComponent>() : nullptr;
	return Locomotion ? FMath::Max(0.f, Locomotion->WalkDistance) : 0.f;
}

FLinearColor UMVMannequinAttackRangeComponent::GetRangeColor() const
{
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	const auto* Action = Enemy ? Enemy->ActionComponent.Get() : nullptr;
	if (Action && Action->IsActionRunning()
		&& (Action->GetActiveActionDomain() == EMVActionDomain::Attack || Action->GetActiveActionDomain() == EMVActionDomain::Skill))
		return AttackingColor;
	return IsTargetInRange() ? InsideColor : OutsideColor;
}

void UMVMannequinAttackRangeComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	ClearRangeLines();
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	UWorld* World = GetWorld();
	if (!Enemy || !World) return;
	const float AttackRadius = bShowAttackRange ? GetAttackRange() : 0.f;
	const float WalkRadius = bShowWalkRange ? GetWalkRange() : 0.f;
	if (AttackRadius <= 0.f && WalkRadius <= 0.f) return;
	if (World->IsGameWorld() && Enemy->StatComponent && Enemy->StatComponent->IsDead()) return;
	const FVector Center = Enemy->GetActorLocation() - FVector::UpVector
		* (Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - HeightOffset);
	ULineBatchComponent* Batcher = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
	if (!Batcher) return;
	RangeLineBatcher = Batcher;
	const uint32 BatchId = GetUniqueID() + 1u;
	TArray<FBatchedLine, TInlineAllocator<128>> Lines;
	auto AppendCircle = [&](float Radius, const FLinearColor& Color)
	{
		if (Radius <= 0.f) return;
		FVector Previous = Center + FVector(Radius, 0.f, 0.f);
		for (int32 Index = 1; Index <= 64; ++Index)
		{
			const float Angle = 2.f * PI * float(Index) / 64.f;
			const FVector Next = Center + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
			Lines.Emplace(Previous, Next, Color, -1.f, LineThickness, 0, BatchId);
			Previous = Next;
		}
	};
	AppendCircle(AttackRadius, GetRangeColor());
	AppendCircle(WalkRadius, WalkRangeColor);
	Batcher->DrawLines(MakeArrayView(Lines));
}

void UMVMannequinAttackRangeComponent::ClearRangeLines()
{
	if (ULineBatchComponent* Batcher = RangeLineBatcher.Get()) Batcher->ClearBatch(GetUniqueID() + 1u);
	RangeLineBatcher.Reset();
}

void UMVMannequinAttackRangeComponent::OnUnregister()
{
	ClearRangeLines();
	Super::OnUnregister();
}
