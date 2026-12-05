#include "Combat/Boss/Mannequin/MVMannequinAttackRangeComponent.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"

static const TArray<FVector>& MannequinRangeUnitCircle()
{
	static const TArray<FVector> Points = []
	{
		TArray<FVector> Result;
		Result.Reserve(65);
		for (int32 Index = 0; Index <= 64; ++Index)
		{
			const float Angle = 2.f * PI * float(Index) / 64.f;
			Result.Emplace(FMath::Cos(Angle), FMath::Sin(Angle), 0.f);
		}
		return Result;
	}();
	return Points;
}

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
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	UWorld* World = GetWorld();
	if (!Enemy || !World) { ClearRangeLines(); return; }
	const float AttackRadius = bShowAttackRange ? GetAttackRange() : 0.f;
	const float WalkRadius = bShowWalkRange ? GetWalkRange() : 0.f;
	if ((AttackRadius <= 0.f && WalkRadius <= 0.f)
		|| (World->IsGameWorld() && Enemy->StatComponent && Enemy->StatComponent->IsDead())) { ClearRangeLines(); return; }
	const FVector Center = Enemy->GetActorLocation() - FVector::UpVector
		* (Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - HeightOffset);
	ULineBatchComponent* Batcher = World->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
	if (!Batcher) return;
	const FLinearColor AttackColor = AttackRadius > 0.f ? GetRangeColor() : FLinearColor::Transparent;
	if (RangeLineBatcher.Get() == Batcher && Center.Equals(LastCenter, 0.001f)
		&& AttackRadius == LastAttackRadius && WalkRadius == LastWalkRadius && LineThickness == LastThickness
		&& AttackColor == LastAttackColor && WalkRangeColor == LastWalkColor) return;
	ClearRangeLines();
	RangeLineBatcher = Batcher;
	LastCenter = Center;
	LastAttackRadius = AttackRadius;
	LastWalkRadius = WalkRadius;
	LastThickness = LineThickness;
	LastAttackColor = AttackColor;
	LastWalkColor = WalkRangeColor;
	++RangeRebuildCount;
	const uint32 BatchId = GetUniqueID() + 1u;
	TArray<FBatchedLine, TInlineAllocator<128>> Lines;
	auto AppendCircle = [&](float Radius, const FLinearColor& Color)
	{
		if (Radius <= 0.f) return;
		const TArray<FVector>& Points = MannequinRangeUnitCircle();
		FVector Previous = Center + Points[0] * Radius;
		for (int32 Index = 1; Index <= 64; ++Index)
		{
			const FVector Next = Center + Points[Index] * Radius;
			Lines.Emplace(Previous, Next, Color, -1.f, LineThickness, 0, BatchId);
			Previous = Next;
		}
	};
	AppendCircle(AttackRadius, AttackColor);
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
