#include "Combat/Common/MVBoxDamageAbility.h"

#include "Character/MVCharacterBase.h"
#include "Combat/Common/MVHitResolverSubsystem.h"
#include "Components/MVStatComponent.h"
#include "Components/MVActionComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "TimerManager.h"

void UMVBoxDamageAbility::StartAbility_Implementation(int32 AbilityIndex)
{
	if (bAbilityActive) return;
	AMVCharacterBase* Character = GetOwnerCharacter();
	UWorld* World = IsValid(Character) ? Character->GetWorld() : nullptr;
	if (!World || !World->IsGameWorld() || Character->IsActorBeingDestroyed()
		|| (Character->StatComponent && Character->StatComponent->IsDead())) return;
	Super::StartAbility_Implementation(AbilityIndex);
	if (!bAbilityActive) return;
	HitActors.Reset();
	BoxWorld = World;
	World->GetTimerManager().SetTimer(BoxTimer, this, &UMVBoxDamageAbility::CheckBoxDamage, 1.0f / 60.0f, true);
	CheckBoxDamage();
}

void UMVBoxDamageAbility::ClearBoxTimer()
{
	if (UWorld* World = BoxWorld.Get()) World->GetTimerManager().ClearTimer(BoxTimer);
	BoxWorld.Reset();
}

void UMVBoxDamageAbility::EndAbility_Implementation()
{
	ClearBoxTimer();
	HitActors.Reset();
	Super::EndAbility_Implementation();
}

void UMVBoxDamageAbility::BeginDestroy()
{
	ClearBoxTimer();
	Super::BeginDestroy();
}

void UMVBoxDamageAbility::GetBoxOffsets(TArray<FVector>& OutOffsets) const
{
	OutOffsets.Reset();
	OutOffsets.Add(BoxOffset);
}

void UMVBoxDamageAbility::CheckBoxDamage()
{
	AMVCharacterBase* Character = GetOwnerCharacter();
	UWorld* World = BoxWorld.Get();
	if (!bAbilityActive || !IsValid(Character) || !World || Character->IsActorBeingDestroyed()
		|| (Character->StatComponent && Character->StatComponent->IsDead()))
	{
		EndAbility_Implementation();
		return;
	}

	const FQuat Rotation = Character->GetActorQuat();
	const FVector Origin = Character->GetActorLocation();
	const FVector HalfExtent = BoxSize.ComponentMax(FVector(1.0f)) * 0.5f;
	TArray<FVector> Offsets;
	GetBoxOffsets(Offsets);

	TArray<FOverlapResult> Overlaps;
	// Overlaps와 같은 순서로 각 결과를 낸 판정 박스 중심
	TArray<FVector> OverlapCenters;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(MVBoxDamage), false, Character);
	for (const FVector& Offset : Offsets)
	{
		TArray<FOverlapResult> BoxOverlaps;
		const FVector Center = Origin + Rotation.RotateVector(Offset);
		World->OverlapMultiByObjectType(BoxOverlaps, Center, Rotation,
			FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeBox(HalfExtent), Params);
		Overlaps.Append(BoxOverlaps);
		OverlapCenters.Reserve(OverlapCenters.Num() + BoxOverlaps.Num());
		for (int32 BoxOverlapIndex = 0; BoxOverlapIndex < BoxOverlaps.Num(); ++BoxOverlapIndex) OverlapCenters.Add(Center);
	}
	UMVHitResolverSubsystem* Resolver = UMVHitResolverSubsystem::Get(World);
	bool bHit = false;

	for (int32 OverlapIndex = 0; OverlapIndex < Overlaps.Num(); ++OverlapIndex)
	{
		const FOverlapResult& Overlap = Overlaps[OverlapIndex];
		if (!bAbilityActive) break;
		AMVCharacterBase* Victim = Cast<AMVCharacterBase>(Overlap.GetActor());
		if (!Resolver || !IsValid(Victim) || Victim == Character || Victim->IsActorBeingDestroyed()
			|| !Victim->IsPlayerControlled() || Victim->IsInvincible() || HitActors.Contains(Victim)
			|| (Victim->StatComponent && Victim->StatComponent->IsDead())) continue;
		FMVHitResolveRequest Request;
		Request.Attacker = Character;
		Request.Victim = Victim;
		Request.AttackInstanceId = GetAttackInstanceId();
		Request.FeedbackTag = GetFeedbackTag();
		Request.DamageMultiplier = AbilityData.DamageMultiplier;
		Request.GroggyDamageMultiplier = AbilityData.GroggyDamageMultiplier;
		Request.HitLaunchData = GetHitLaunchData();
		ApplyRowHitToResolveRequest(Request);
		// 맞은 부위 판정용. 판정 박스 안에서 피해자 중심에 가장 가까운 점
		const FVector& BoxCenter = OverlapCenters[OverlapIndex];
		const FVector VictimLocal = Rotation.UnrotateVector(Victim->GetActorLocation() - BoxCenter);
		Request.HitLocation = BoxCenter + Rotation.RotateVector(VictimLocal.BoundToBox(-HalfExtent, HalfExtent));
		HitActors.Add(Victim);
		// TODO(DodgeHitTrace): 회피 중 피격 조사용 임시 로그
		{
			const UAnimMontage* VictimMontage = Victim->ActionComponent ? Victim->ActionComponent->GetActiveActionMontage() : nullptr;
			const UAnimInstance* VictimAnim = Victim->GetMesh() ? Victim->GetMesh()->GetAnimInstance() : nullptr;
			const UAnimInstance* AttackerAnim = Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
			const UAnimMontage* AttackerMontage = AttackerAnim ? AttackerAnim->GetCurrentActiveMontage() : nullptr;
			UE_LOG(LogTemp, Warning, TEXT("[DodgeHitTrace] F=%llu T=%.3f Hit Attacker=%s Ability=%s AttackerMontage=%s AttackerPos=%.3f VictimMontage=%s Pos=%.3f Lying=%d"),
				GFrameCounter, World->GetTimeSeconds(), *GetNameSafe(Character), *GetNameSafe(GetClass()),
				*GetNameSafe(AttackerMontage), AttackerMontage ? AttackerAnim->Montage_GetPosition(AttackerMontage) : -1.0f, *GetNameSafe(VictimMontage),
				VictimAnim && VictimMontage ? VictimAnim->Montage_GetPosition(VictimMontage) : -1.0f, Victim->GetCharacterIsLying() ? 1 : 0);
		}
		FMVResolvedHitData Resolved;
		if (Resolver->ResolveAttackHit(Request, Resolved)) bHit = true;
		else if (!Resolved.bBlocked) HitActors.Remove(Victim);
	}
#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		for (const FVector& Offset : Offsets)
		{
			const FVector Center = Origin + Rotation.RotateVector(Offset);
			DrawDebugBox(World, Center, HalfExtent, Rotation, bHit ? FColor::Green : FColor::Yellow, false, 0.05f, 0, 2.0f);
		}
	}
#endif
}
