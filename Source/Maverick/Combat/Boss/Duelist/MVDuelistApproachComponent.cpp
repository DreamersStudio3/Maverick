#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Duelist/MVDuelistDash.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

UMVDuelistApproachComponent::UMVDuelistApproachComponent()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Material(TEXT("/Engine/EngineMaterials/EmissiveMeshMaterial.EmissiveMeshMaterial"));
	DashMaterial = Material.Object;
}

bool UMVDuelistApproachComponent::CanContinue(const AActor* Target) const
{
	const ACharacter* Pawn = Cast<ACharacter>(GetOwner());
	if (!Pawn || !IsValid(Target) || Target->IsActorBeingDestroyed() || !Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;
	const UMVStatComponent* Stat = Pawn->FindComponentByClass<UMVStatComponent>();
	const UMVActionComponent* Action = Pawn->FindComponentByClass<UMVActionComponent>();
	return Stat && !Stat->IsDead() && !Stat->IsGroggy() && Action && !Action->IsActionRunning();
}

bool UMVDuelistApproachComponent::IsInAttackRange(const AActor* Target) const
{
	return IsValid(Target) && !Target->IsActorBeingDestroyed() && GetOwner()->GetDistanceTo(Target) <= AttackRange;
}

bool UMVDuelistApproachComponent::FindDestination(const AActor* Target, FVector& End) const
{
	if (!bDashChosenForChase || !CanContinue(Target) || MotionId || GetWorld()->GetTimeSeconds() < NextReadyTime
		|| StopRange <= 0 || StopRange >= AttackRange || Duration <= 0 || ForwardDistance <= 0) return false;
	const ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	const FVector Start = Pawn->GetActorLocation();
	const FVector Delta = Target->GetActorLocation() - Start;
	const float Travel = Delta.Size2D() - StopRange;
	const UCharacterMovementComponent* Movement = Pawn->GetCharacterMovement();
	if (Delta.Size2D() <= AttackRange || Travel > MaxTravel || FMath::Abs(Delta.Z) > Movement->MaxStepHeight) return false;
	End = Start + Delta.GetSafeNormal2D() * Travel;
	FVector Waypoint;
	return (LeftWeight > 0 && HasPatternPath(Target, End, 0, Waypoint))
		|| (RightWeight > 0 && HasPatternPath(Target, End, 1, Waypoint))
		|| (ForwardWeight > 0 && HasPatternPath(Target, End, 2, Waypoint));
}

bool UMVDuelistApproachComponent::StartApproach(AActor* Target)
{
	FVector End;
	if (!FindDestination(Target, End)) return false;
	ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	const float Weights[] = {FMath::Max(0.f, LeftWeight), FMath::Max(0.f, RightWeight), FMath::Max(0.f, ForwardWeight)};
	FVector Waypoints[3];
	FVector Destinations[3];
	float ValidWeights[3] = {};
	float Total = 0.f;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (Weights[Index] > 0 && HasPatternPath(Target, Destinations[Index], Index, Waypoints[Index]))
		{
			ValidWeights[Index] = Weights[Index];
			Total += Weights[Index];
		}
	}
	if (Total <= 0) return false;
	float Roll = FMath::FRand() * Total;
	int32 Selected = 2;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		if (ValidWeights[Index] <= 0) continue;
		Selected = Index;
		Roll -= ValidWeights[Index];
		if (Roll <= 0) break;
	}
	FinalDestination = Destinations[Selected];
	bFirstLeg = true;
	CurrentPattern = Selected == 0 ? TEXT("왼쪽 → 앞") : Selected == 1 ? TEXT("오른쪽 → 앞") : TEXT("앞 → 앞");
	UE_LOG(LogTemp, Log, TEXT("[DuelistApproach] Owner=%s Pattern=%s Weights=%.0f/%.0f/%.0f"), *GetNameSafe(Pawn), *CurrentPattern, LeftWeight, RightWeight, ForwardWeight);
	MotionId = MVDuelistDash::Start(Pawn, Waypoints[Selected], Duration * 0.5f, TEXT("DuelistApproach"));
	if (auto Source = Pawn->GetCharacterMovement()->GetRootMotionSourceByID(MotionId))
		Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
	if (!MotionId) return false;
	if (USkeletalMeshComponent* Mesh = Pawn->GetMesh(); Mesh && DashMaterial)
	{
		if (!DashFlash) DashFlash = UMaterialInstanceDynamic::Create(DashMaterial, this);
		DashFlash->SetVectorParameterValue(TEXT("Color"), DashColor);
		DashFlash->SetVectorParameterValue(TEXT("EmissiveColor"), DashColor);
		for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
		{
			PreviousMaterials.Add(Mesh->GetMaterial(Slot));
			Mesh->SetMaterial(Slot, DashFlash);
		}
	}

	NextReadyTime = GetWorld()->GetTimeSeconds() + Cooldown;
	return true;
}

bool UMVDuelistApproachComponent::TurnTowards(const AActor* Target, float DeltaSeconds) const
{
	AActor* Owner = GetOwner();
	if (!Owner || !IsValid(Target)) return true;
	const FVector Direction = (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D();
	if (Direction.IsNearlyZero()) return true;
	FRotator Rotation = Owner->GetActorRotation();
	const float DesiredYaw = Direction.Rotation().Yaw;
	Rotation.Yaw = FMath::FixedTurn(Rotation.Yaw, DesiredYaw, FMath::Max(1.f, TurnRate) * DeltaSeconds);
	Owner->SetActorRotation(Rotation);
	return FMath::Abs(FMath::FindDeltaAngleDegrees(Rotation.Yaw, DesiredYaw)) <= 2.f;
}

bool UMVDuelistApproachComponent::IsMoving() const
{
	const ACharacter* Pawn = Cast<ACharacter>(GetOwner());
	return MotionId && Pawn && Pawn->GetCharacterMovement()->GetRootMotionSourceByID(MotionId).IsValid();
}

void UMVDuelistApproachComponent::StopApproach()
{
	if (MotionId)
	{
		if (ACharacter* Pawn = Cast<ACharacter>(GetOwner()))
		{
			auto* Movement = Pawn->GetCharacterMovement();
			if (auto Source = Movement->GetRootMotionSourceByID(MotionId))
			{
				Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
				Source->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
				Movement->RemoveRootMotionSourceByID(MotionId);
			}
		}
		if (ACharacter* Owner = Cast<ACharacter>(GetOwner()))
		{
			USkeletalMeshComponent* Mesh = Owner->GetMesh();
			for (int32 Slot = 0; Mesh && Slot < PreviousMaterials.Num() && Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (Mesh->GetMaterial(Slot) == DashFlash) Mesh->SetMaterial(Slot, PreviousMaterials[Slot]);
			}
		}
		PreviousMaterials.Reset();
		bFirstLeg = false;
		MotionId = 0;
	}
}

void UMVDuelistApproachComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	StopApproach();
	Super::EndPlay(Reason);
}

bool UMVDuelistApproachComponent::HasPatternPath(const AActor* Target, FVector& End, int32 Pattern, FVector& Waypoint) const
{
	const ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	const FVector Start = Pawn->GetActorLocation();
	const FVector Forward = (Target->GetActorLocation() - Start).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float Side = Pattern == 0 ? -SideDistance : Pattern == 1 ? SideDistance : 0.f;
	Waypoint = Start + (Pattern == 2 ? Forward * ForwardDistance : Right * Side);
	End = Waypoint + Forward * ForwardDistance;
	return MVDuelistDash::HasPath(Pawn, Target, Waypoint)
		&& MVDuelistDash::HasPath(Pawn, Target, End, &Waypoint);
}

bool UMVDuelistApproachComponent::AdvanceApproach()
{
	if (IsMoving()) return true;
	if (!bFirstLeg) return false;
	bFirstLeg = false;
	ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	if (!MVDuelistDash::HasPath(Pawn, nullptr, FinalDestination)) return false;
	MotionId = MVDuelistDash::Start(Pawn, FinalDestination, Duration * 0.5f, TEXT("DuelistApproach"));
	return MotionId != 0;
}

void UMVDuelistApproachComponent::BeginChase()
{
	bDashChosenForChase = ApproachChance >= 100.f || (ApproachChance > 0.f && FMath::FRand() * 100.f < ApproachChance);
	UE_LOG(LogTemp, Log, TEXT("[DuelistApproach] Owner=%s Chance=%.0f%% Chase=%s"),
		*GetNameSafe(GetOwner()), ApproachChance, bDashChosenForChase ? TEXT("대시 접근") : TEXT("달리기 접근"));
}