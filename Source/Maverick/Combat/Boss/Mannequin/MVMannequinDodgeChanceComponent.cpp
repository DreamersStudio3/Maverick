#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MVAnimNotify_AttackNotice.h"
#include "Struct/MVAIDodgeTypes.h"
#include "UObject/ConstructorHelpers.h"
#include "Combat/Boss/Duelist/MVDuelistDash.h"

namespace MannequinDodgeChance
{
bool HasAttackNotice(const UAnimSequenceBase* Animation)
{
	return Animation && Animation->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& Event)
	{
		return Event.Notify && Event.Notify->IsA<UMVAnimNotify_AttackNotice>();
	});
}

bool MontageHasAttackNotice(const UAnimMontage* Montage)
{
	if (!Montage) return false;
	if (HasAttackNotice(Montage)) return true;
	for (const auto& Slot : Montage->SlotAnimTracks)
		for (const auto& Segment : Slot.AnimTrack.AnimSegments)
			if (HasAttackNotice(Segment.GetAnimReference())) return true;
	return false;
}
}

UMVMannequinDodgeChanceComponent::UMVMannequinDodgeChanceComponent()
{
	static ConstructorHelpers::FObjectFinder<UAnimMontage> BackStep(TEXT("/Game/ArtAssets/Animations/PC/OneHand/Dodge/AM_1H_Step_B"));
	EvasionMontage = BackStep.Object;
	bUseAnimationRootMotion = true;
}

bool UMVMannequinDodgeChanceComponent::ShouldEvade(AActor* Attacker)
{
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	if (!Enemy || !Enemy->StatComponent || Enemy->StatComponent->IsDead() || Enemy->StatComponent->IsGroggy()
		|| !Enemy->ActionComponent || !Enemy->ActionComponent->CanInterruptActiveAction()
		|| !Enemy->GetCharacterMovement()->IsMovingOnGround() || IsEvasionPlaying()) return false;
	FVector End;
	if (bUseAnimationRootMotion && !MVDuelistDash::HasAnimationPath(Enemy, Attacker, EvasionMontage, End)) return false;
	return Super::ShouldEvade(Attacker);
}

void UMVMannequinDodgeChanceComponent::BindThreatTarget(AActor* Target)
{
	const auto* Pawn = Cast<APawn>(Target);
	UMVActionComponent* Next = Pawn && Pawn->IsPlayerControlled() ? Pawn->FindComponentByClass<UMVActionComponent>() : nullptr;
	if (ThreatAction.Get() == Next) return;
	if (UMVActionComponent* Previous = ThreatAction.Get())
		Previous->OnActionStarted.RemoveDynamic(this, &ThisClass::OnThreatActionStarted);
	ThreatAction = Next;
	if (Next) Next->OnActionStarted.AddUniqueDynamic(this, &ThisClass::OnThreatActionStarted);
}

void UMVMannequinDodgeChanceComponent::OnThreatActionStarted(FName TableName, FName RowName)
{
	const UMVActionComponent* Action = ThreatAction.Get();
	auto* Enemy = Cast<AMVEnemy>(GetOwner());
	AActor* AttackingActor = Action ? Action->GetOwner() : nullptr;
	if (!Enemy || !AttackingActor || Enemy->AttackTarget != AttackingActor || Enemy->GetDistanceTo(AttackingActor) > AttackNoticeRange) return;
	const EMVActionDomain Domain = Action->GetActiveActionDomain();
	if (Domain != EMVActionDomain::Attack && Domain != EMVActionDomain::Skill) return;
	if (MannequinDodgeChance::MontageHasAttackNotice(Action->GetActiveActionMontage())) return;
	FMVAIDodgeRequest Notice;
	Notice.ThreatActor = AttackingActor;
	Notice.ThreatLocation = AttackingActor->GetActorLocation();
	Notice.DistanceToThreat = Enemy->GetDistanceTo(AttackingActor);
	const FVector LocalThreat = Enemy->GetActorQuat().UnrotateVector(Notice.ThreatLocation - Enemy->GetActorLocation());
	Notice.AngleToThreat = FMath::RadiansToDegrees(FMath::Atan2(LocalThreat.Y, LocalThreat.X));
	const bool bSent = Enemy->ReceiveAttackNotice(Notice);
	UE_LOG(LogTemp, Verbose, TEXT("[MannequinAttackNotice] Frame=%llu Owner=%s Threat=%s Row=%s.%s Sent=%d"),
		GFrameCounter, *GetNameSafe(Enemy), *GetNameSafe(AttackingActor), *TableName.ToString(), *RowName.ToString(), bSent);
}

void UMVMannequinDodgeChanceComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	BindThreatTarget(nullptr);
	Super::EndPlay(Reason);
}

