#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Duelist/MVDuelistDash.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimationAsset.h"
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
	if (bUseAttackRangeForDash)
	{
		const auto* Pawn = Cast<ACharacter>(GetOwner());
		if (!Pawn || !IsValid(Target)) return false;
		const FVector Delta = Target->GetActorLocation() - Pawn->GetActorLocation();
		return Delta.SizeSquared2D() <= FMath::Square(AttackRange)
			&& FMath::Abs(Delta.Z) <= Pawn->GetCharacterMovement()->MaxStepHeight;
	}
	return IsValid(Target) && !Target->IsActorBeingDestroyed() && GetOwner()->GetDistanceTo(Target) <= AttackRange;
}

bool UMVDuelistApproachComponent::FindDestination(const AActor* Target, FVector& End) const
{
	if (!bDashChosenForChase || !CanContinue(Target) || MotionId || PlayingDashMontage || GetWorld()->GetTimeSeconds() < NextReadyTime) return false;
	if (bUseAnimationRootMotion ? DashPlayRate <= 0.f : (Duration <= 0.f || ForwardDistance <= 0.f)) return false;
	if (!bUseAttackRangeForDash && DashStartDistance <= 0.f && (StopRange <= 0.f || StopRange >= AttackRange)) return false;
	const ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	const FVector Start = Pawn->GetActorLocation();
	const FVector Delta = Target->GetActorLocation() - Start;
	const float StartDistance = bUseAttackRangeForDash ? AttackRange : DashStartDistance > 0.f ? DashStartDistance : StopRange + MaxTravel;
	const UCharacterMovementComponent* Movement = Pawn->GetCharacterMovement();
	if ((!bUseAttackRangeForDash && Delta.Size2D() <= AttackRange)
		|| Delta.Size2D() > StartDistance || FMath::Abs(Delta.Z) > Movement->MaxStepHeight) return false;
	if (bUseAttackRangeForDash)
		if (const auto* TargetCharacter = Cast<ACharacter>(Target))
			if (Delta.Size2D() <= Pawn->GetCapsuleComponent()->GetScaledCapsuleRadius()
				+ TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f) return false;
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
	bFirstLegIsLeft = Selected == 0;
	CurrentPattern = Selected == 0 ? TEXT("왼쪽 → 앞") : Selected == 1 ? TEXT("오른쪽 → 앞") : TEXT("앞 → 앞");
	UE_LOG(LogTemp, Log, TEXT("[DuelistApproach] Owner=%s Pattern=%s Weights=%.0f/%.0f/%.0f Distance=%.1f StartDistance=%.1f"),
		*GetNameSafe(Pawn), *CurrentPattern, LeftWeight, RightWeight, ForwardWeight,
		FVector::Dist2D(Pawn->GetActorLocation(), Target->GetActorLocation()),
		bUseAttackRangeForDash ? AttackRange : DashStartDistance > 0.f ? DashStartDistance : StopRange + MaxTravel);
	ApproachTarget = Target;
	UAnimMontage* Montage = Selected == 0 ? DashLeftMontage : Selected == 1 ? DashRightMontage : DashForwardMontage;
	if (bUseAnimationRootMotion)
	{
		Pawn->GetCharacterMovement()->StopMovementImmediately();
		if (!PlayDashMontage(Montage)) { StopApproach(); return false; }
	}
	else
	{
		MotionId = MVDuelistDash::Start(Pawn, Waypoints[Selected], Duration * 0.5f, TEXT("DuelistApproach"));
		if (auto Source = Pawn->GetCharacterMovement()->GetRootMotionSourceByID(MotionId))
			Source->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::MaintainLastRootMotionVelocity;
		if (!MotionId) { StopApproach(); return false; }
		PlayDashMontage(Montage);
	}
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
	if (bUseAnimationRootMotion)
	{
		const UAnimInstance* Anim = Pawn && Pawn->GetMesh() ? Pawn->GetMesh()->GetAnimInstance() : nullptr;
		return PlayingDashMontage && Anim && Anim->Montage_IsActive(PlayingDashMontage);
	}
	return MotionId && Pawn && Pawn->GetCharacterMovement()->GetRootMotionSourceByID(MotionId).IsValid();
}

void UMVDuelistApproachComponent::StopApproach()
{
	ApproachTarget.Reset();
	StopDashMontage();
	if (bUseAnimationRootMotion)
		if (ACharacter* Pawn = Cast<ACharacter>(GetOwner())) Pawn->GetCharacterMovement()->StopMovementImmediately();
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
		MotionId = 0;
	}
	if (ACharacter* Owner = Cast<ACharacter>(GetOwner()))
	{
		USkeletalMeshComponent* Mesh = Owner->GetMesh();
		for (int32 Slot = 0; Mesh && Slot < PreviousMaterials.Num() && Slot < Mesh->GetNumMaterials(); ++Slot)
			if (Mesh->GetMaterial(Slot) == DashFlash) Mesh->SetMaterial(Slot, PreviousMaterials[Slot]);
	}
	PreviousMaterials.Reset();
	bFirstLeg = false;
	bFirstLegIsLeft = false;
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
	const bool bAllowTargetContact = bUseAttackRangeForDash || DashStartDistance > 0.f;
	if (bUseAnimationRootMotion)
	{
		const UAnimMontage* First = Pattern == 0 ? DashLeftMontage : Pattern == 1 ? DashRightMontage : DashForwardMontage;
		return MVDuelistDash::HasAnimationPath(Pawn, Target, First, Waypoint, nullptr, bAllowTargetContact)
			&& MVDuelistDash::HasAnimationPath(Pawn, Target, DashForwardMontage, End, &Waypoint, bAllowTargetContact);
	}
	const FVector Forward = (Target->GetActorLocation() - Start).GetSafeNormal2D();
	const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward);
	const float Side = Pattern == 0 ? -SideDistance : Pattern == 1 ? SideDistance : 0.f;
	Waypoint = Start + (Pattern == 2 ? Forward * ForwardDistance : Right * Side);
	End = Waypoint + Forward * ForwardDistance;
	return MVDuelistDash::HasPath(Pawn, Target, Waypoint, nullptr, bAllowTargetContact)
		&& MVDuelistDash::HasPath(Pawn, Target, End, &Waypoint, bAllowTargetContact);
}

bool UMVDuelistApproachComponent::AdvanceApproach()
{
	if (bUseAttackRangeForDash || DashStartDistance > 0.f)
	{
		const auto* OwnerCharacter = Cast<ACharacter>(GetOwner());
		const auto* TargetCharacter = Cast<ACharacter>(ApproachTarget.Get());
		if (OwnerCharacter && TargetCharacter)
		{
			const float ContactDistance = OwnerCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius()
				+ TargetCharacter->GetCapsuleComponent()->GetScaledCapsuleRadius() + 3.f;
			if (FVector::Dist2D(OwnerCharacter->GetActorLocation(), TargetCharacter->GetActorLocation()) <= ContactDistance)
				return false;
		}
	}
	bool bCanChainLeft = false;
	if (bUseAnimationRootMotion && bFirstLeg && bFirstLegIsLeft && PlayingDashMontage)
	{
		const auto* Pawn = Cast<ACharacter>(GetOwner());
		const UAnimInstance* Anim = Pawn ? Pawn->GetMesh()->GetAnimInstance() : nullptr;
		if (Anim)
		{
			const float Length = PlayingDashMontage->GetPlayLength();
			const float Position = FMath::Clamp(Anim->Montage_GetPosition(PlayingDashMontage), 0.f, Length);
			const FVector Full = PlayingDashMontage->ExtractRootMotionFromTrackRange(0.f, Length, FAnimExtractContext(Length, true)).GetTranslation();
			const FVector Current = PlayingDashMontage->ExtractRootMotionFromTrackRange(0.f, Position, FAnimExtractContext(Position, true)).GetTranslation();
			// 이동 대부분이 끝나면 마무리 자세 대신 다음 스텝으로 연결한다. 재생 속도가 바뀌어도 같은 루트 구간 사용.
			bCanChainLeft = Full.SizeSquared2D() > 1.f && Current.Size2D() >= Full.Size2D() * 0.95f;
		}
	}
	if (IsMoving() && !bCanChainLeft) return true;
	if (!bFirstLeg) return false;
	bFirstLeg = false;
	ACharacter* Pawn = CastChecked<ACharacter>(GetOwner());
	const bool bAllowTargetContact = bUseAttackRangeForDash || DashStartDistance > 0.f;
	if (bUseAnimationRootMotion)
	{
		FVector End;
		return MVDuelistDash::HasAnimationPath(Pawn, ApproachTarget.Get(), DashForwardMontage, End, nullptr, bAllowTargetContact)
			&& PlayDashMontage(DashForwardMontage);
	}
	if (!MVDuelistDash::HasPath(Pawn, bAllowTargetContact ? ApproachTarget.Get() : nullptr,
		FinalDestination, nullptr, bAllowTargetContact)) return false;
	MotionId = MVDuelistDash::Start(Pawn, FinalDestination, Duration * 0.5f, TEXT("DuelistApproach"));
	if (MotionId) PlayDashMontage(DashForwardMontage);
	return MotionId != 0;
}

bool UMVDuelistApproachComponent::PlayDashMontage(UAnimMontage* Montage)
{
	StopDashMontage();
	const auto* Pawn = Cast<ACharacter>(GetOwner());
	UAnimInstance* Anim = Pawn && Pawn->GetMesh() ? Pawn->GetMesh()->GetAnimInstance() : nullptr;
	if (!Montage || !Anim || (bUseAnimationRootMotion ? DashPlayRate <= 0.f : Duration <= 0.f)) return false;
	const float Rate = bUseAnimationRootMotion ? DashPlayRate : Montage->GetPlayLength() / (Duration * 0.5f);
	if (bUseAnimationRootMotion)
	{
		RootMotionAnimation = Anim;
		PreviousRootMotionMode = Anim->RootMotionMode;
		Anim->SetRootMotionMode(ERootMotionMode::RootMotionFromMontagesOnly);
	}
	if (Anim->Montage_Play(Montage, Rate) <= 0.f) { StopDashMontage(); return false; }
	PlayingDashMontage = Montage;
	// 거리 기반 보스만 몽타주 이동을 차단한다. 애니메이션 방식은 엔진이 캡슐에 루트 이동을 적용한다.
	if (!bUseAnimationRootMotion)
		if (auto* Instance = Anim->GetActiveInstanceForMontage(Montage)) Instance->PushDisableRootMotion();
	return true;
}

void UMVDuelistApproachComponent::StopDashMontage()
{
	const auto* Pawn = Cast<ACharacter>(GetOwner());
	if (UAnimInstance* Anim = Pawn && Pawn->GetMesh() ? Pawn->GetMesh()->GetAnimInstance() : nullptr)
	{
		if (PlayingDashMontage)
		{
			if (auto* Instance = Anim->GetActiveInstanceForMontage(PlayingDashMontage)) Instance->PushDisableRootMotion();
			Anim->Montage_Stop(0.06f, PlayingDashMontage);
		}
	}
	if (UAnimInstance* Anim = RootMotionAnimation.Get())
		Anim->SetRootMotionMode(static_cast<ERootMotionMode::Type>(PreviousRootMotionMode));
	RootMotionAnimation.Reset();
	PlayingDashMontage = nullptr;
}

void UMVDuelistApproachComponent::BeginChase()
{
	bDashChosenForChase = ApproachChance >= 100.f || (ApproachChance > 0.f && FMath::FRand() * 100.f < ApproachChance);
	UE_LOG(LogTemp, Log, TEXT("[DuelistApproach] Owner=%s Chance=%.0f%% Chase=%s"),
		*GetNameSafe(GetOwner()), ApproachChance, bDashChosenForChase ? TEXT("대시 접근") : TEXT("달리기 접근"));
}
