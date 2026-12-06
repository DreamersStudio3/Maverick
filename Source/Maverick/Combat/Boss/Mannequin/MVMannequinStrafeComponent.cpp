#include "Combat/Boss/Mannequin/MVMannequinStrafeComponent.h"
#include "AI/Controller/MVAIController.h"
#include "AITypes.h"
#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Duelist/MVDuelistDash.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

float UMVMannequinStrafeComponent::GetCooldownRemaining() const
{
	return GetWorld() ? FMath::Max(0.f, float(NextAllowedTime - GetWorld()->GetTimeSeconds())) : 0.f;
}

bool UMVMannequinStrafeComponent::CanStartStrafe(const AActor* Target) const
{
	const auto* Boss = Cast<AMVMannequinBoss>(GetOwner());
	const auto* AI = Boss ? Cast<AMVAIController>(Boss->GetController()) : nullptr;
	const auto* Approach = Boss ? Boss->FindComponentByClass<UMVDuelistApproachComponent>() : nullptr;
	if (!bEnabled || bIsStrafing || !Boss || !IsValid(Target) || !AI || !Approach || !GetWorld()
		|| Boss->AttackTarget != Target || AI->TargetActor != Target || GetCooldownRemaining() > 0.f
		|| !Boss->StatComponent || Boss->StatComponent->IsDead() || Boss->StatComponent->IsGroggy()
		|| !Boss->ActionComponent || Boss->ActionComponent->IsActionRunning()
		|| !Boss->GetCharacterMovement()->IsMovingOnGround() || Approach->IsMoving() || Approach->IsInAttackRange(Target)
		|| MinDuration <= 0.f || MaxDuration <= 0.f) return false;
	const FVector Delta = Target->GetActorLocation() - Boss->GetActorLocation();
	const float Lower = FMath::Max(MinDistance, Approach->AttackRange + 25.f);
	return MaxDistance >= Lower && Delta.Size2D() >= Lower && Delta.Size2D() <= MaxDistance
		&& FMath::Abs(Delta.Z) <= Boss->GetCharacterMovement()->MaxStepHeight;
}

bool UMVMannequinStrafeComponent::BuildMoveDirection(const AActor* Target, const float Sign, FVector& Direction) const
{
	const auto* Boss = Cast<AMVMannequinBoss>(GetOwner());
	if (!Boss || !IsValid(Target)) return false;
	const FVector Offset = Boss->GetActorLocation() - Target->GetActorLocation();
	const float Distance = Offset.Size2D();
	if (Distance <= KINDA_SMALL_NUMBER) return false;
	const auto* Approach = Boss->FindComponentByClass<UMVDuelistApproachComponent>();
	const float Lower = FMath::Max(MinDistance, Approach ? Approach->AttackRange + 25.f : MinDistance);
	if (MaxDistance < Lower) return false;
	const float Radius = FMath::Clamp(DesiredDistance, Lower, MaxDistance);
	const FVector Radial = Offset.GetSafeNormal2D();
	const FVector Tangent = FVector::CrossProduct(FVector::UpVector, Radial) * Sign;
	const float Correction = FMath::Clamp((Radius - Distance) / FMath::Max(1.f, DistanceCorrectionRange), -1.f, 1.f);
	Direction = (Tangent + Radial * Correction * FMath::Clamp(DistanceCorrectionWeight, 0.f, 1.f)).GetSafeNormal2D();
	return !Direction.IsNearlyZero();
}

bool UMVMannequinStrafeComponent::HasMovePath(const AActor* Target, const float Sign, FVector& Direction) const
{
	const auto* Boss = Cast<AMVMannequinBoss>(GetOwner());
	return Boss && BuildMoveDirection(Target, Sign, Direction)
		&& MVDuelistDash::HasPath(Boss, Target, Boss->GetActorLocation() + Direction * FMath::Max(1.f, LookAheadDistance));
}

bool UMVMannequinStrafeComponent::ShouldEnterStrafe(AActor* Target)
{
	if (!CanStartStrafe(Target) || Chance <= 0.f) return false;
	if (LastDecisionFrame == GFrameCounter && LastDecisionTarget.Get() == Target) return bLastDecisionResult;
	FVector Direction;
	if (!HasMovePath(Target, 1.f, Direction) && !HasMovePath(Target, -1.f, Direction)) return false;
	LastDecisionFrame = GFrameCounter;
	LastDecisionTarget = Target;
	bLastDecisionResult = Chance >= 100.f || FMath::FRand() * 100.f < Chance;
	if (!bLastDecisionResult) NextAllowedTime = GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Cooldown);
	return bLastDecisionResult;
}

bool UMVMannequinStrafeComponent::StartStrafe(AActor* Target)
{
	if (!CanStartStrafe(Target)) return false;
	float Sign = FMath::FRand() * 100.f < ClockwiseChance ? -1.f : 1.f;
	FVector Direction;
	if (!HasMovePath(Target, Sign, Direction))
	{
		Sign = -Sign;
		if (!HasMovePath(Target, Sign, Direction)) return false;
	}
	auto* Boss = CastChecked<AMVMannequinBoss>(GetOwner());
	auto* AI = CastChecked<AMVAIController>(Boss->GetController());
	auto* Movement = Boss->GetCharacterMovement();
	PreviousFocus = AI->GetFocusActorForPriority(EAIFocusPriority::Gameplay);
	PreviousFocalPoint = AI->GetFocalPointForPriority(EAIFocusPriority::Gameplay);
	bPreviousOrientToMovement = Movement->bOrientRotationToMovement;
	bPreviousControllerDesiredRotation = Movement->bUseControllerDesiredRotation;
	PreviousRotationRate = Movement->RotationRate;
	bPreviousControllerYaw = Boss->bUseControllerRotationYaw;
	bPreviousWantsToStrafe = Boss->CharacterInputState.WantsToStrafe;
	bPreviousWantsToSprint = Boss->CharacterInputState.WantsToSprint;
	StrafeTarget = Target;
	StrafeController = AI;
	CurrentDirection = Sign;
	ElapsedTime = 0.f;
	ChosenDuration = FMath::FRandRange(FMath::Min(MinDuration, MaxDuration), FMath::Max(MinDuration, MaxDuration));
	bReversedForObstacle = false;
	bIsStrafing = true;
	Boss->ConsumeMovementInputVector();
	Movement->StopMovementImmediately();
	Boss->CharacterInputState.WantsToStrafe = true;
	Boss->CharacterInputState.WantsToSprint = false;
	Boss->bUseControllerRotationYaw = false;
	if (Boss->BossLocomotion) Boss->BossLocomotion->SetStrafeWalkRequested(true);
	AI->SetFocus(Target, EAIFocusPriority::Gameplay);
	return true;
}

bool UMVMannequinStrafeComponent::UpdateStrafe(const float DeltaTime)
{
	auto* Boss = Cast<AMVMannequinBoss>(GetOwner());
	auto* AI = StrafeController.Get();
	AActor* Target = StrafeTarget.Get();
	const auto* Approach = Boss ? Boss->FindComponentByClass<UMVDuelistApproachComponent>() : nullptr;
	if (!bIsStrafing || !bEnabled || !Boss || !AI || !IsValid(Target) || !Approach
		|| Boss->GetController() != AI || AI->TargetActor != Target || Boss->AttackTarget != Target
		|| AI->GetFocusActorForPriority(EAIFocusPriority::Gameplay) != Target
		|| !Boss->StatComponent || Boss->StatComponent->IsDead() || Boss->StatComponent->IsGroggy()
		|| !Boss->ActionComponent || Boss->ActionComponent->IsActionRunning()
		|| !Boss->GetCharacterMovement()->IsMovingOnGround() || Approach->IsInAttackRange(Target)
		|| FVector::Dist2D(Boss->GetActorLocation(), Target->GetActorLocation()) > MaxDistance) return false;
	ElapsedTime += DeltaTime;
	if (ElapsedTime >= ChosenDuration) return false;
	FVector Direction;
	if (!HasMovePath(Target, CurrentDirection, Direction))
	{
		if (bReversedForObstacle || !HasMovePath(Target, -CurrentDirection, Direction)) return false;
		CurrentDirection = -CurrentDirection;
		bReversedForObstacle = true;
	}
	Boss->AddMovementInput(Direction);
	return true;
}

void UMVMannequinStrafeComponent::StopStrafe()
{
	if (!bIsStrafing) return;
	if (auto* Boss = Cast<AMVMannequinBoss>(GetOwner()))
	{
		Boss->CharacterInputState.WantsToStrafe = bPreviousWantsToStrafe;
		Boss->CharacterInputState.WantsToSprint = bPreviousWantsToSprint;
		Boss->bUseControllerRotationYaw = bPreviousControllerYaw;
		if (Boss->BossLocomotion) Boss->BossLocomotion->SetStrafeWalkRequested(false);
		auto* Movement = Boss->GetCharacterMovement();
		Movement->bOrientRotationToMovement = bPreviousOrientToMovement;
		Movement->bUseControllerDesiredRotation = bPreviousControllerDesiredRotation;
		Movement->RotationRate = PreviousRotationRate;
		Boss->ConsumeMovementInputVector();
		Movement->StopMovementImmediately();
	}
	if (AMVAIController* AI = StrafeController.Get())
	{
		if (AI->GetFocusActorForPriority(EAIFocusPriority::Gameplay) == StrafeTarget.Get())
		{
			if (PreviousFocus.IsValid()) AI->SetFocus(PreviousFocus.Get(), EAIFocusPriority::Gameplay);
			else if (FAISystem::IsValidLocation(PreviousFocalPoint)) AI->SetFocalPoint(PreviousFocalPoint, EAIFocusPriority::Gameplay);
			else AI->ClearFocus(EAIFocusPriority::Gameplay);
		}
	}
	bIsStrafing = false;
	CurrentDirection = 0.f;
	NextAllowedTime = GetWorld() ? GetWorld()->GetTimeSeconds() + FMath::Max(0.f, Cooldown) : 0.0;
	StrafeTarget.Reset();
	StrafeController.Reset();
	PreviousFocus.Reset();
}

void UMVMannequinStrafeComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopStrafe();
	Super::EndPlay(Reason);
}
