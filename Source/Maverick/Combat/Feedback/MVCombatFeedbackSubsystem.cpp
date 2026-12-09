#include "Combat/Feedback/MVCombatFeedbackSubsystem.h"

#include "Camera/CameraShakeBase.h"
#include "Character/MVCharacterBase.h"
#include "Combat/Common/MVHitResolverSubsystem.h"
#include "Combat/Feedback/MVCombatFeedbackSettings.h"
#include "Combat/Feedback/MVCombatFeedbackTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Tags/MVGameplayTags.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogMVCombatFeedback, Log, All);

void UMVCombatFeedbackSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	UMVHitResolverSubsystem* HitResolver = Collection.InitializeDependency<UMVHitResolverSubsystem>();

	const UMVCombatFeedbackSettings* Settings = GetDefault<UMVCombatFeedbackSettings>();
	Definition = Settings ? Settings->DefinitionAsset.LoadSynchronous() : nullptr;
	if (!Definition)
	{
		UE_LOG(LogMVCombatFeedback, Warning, TEXT("Combat feedback definition is not set. Camera shake and hit stop are disabled."));
	}

	if (HitResolver)
	{
		HitResolver->OnHitResolved.AddUniqueDynamic(this, &UMVCombatFeedbackSubsystem::HandleHitResolved);
	}
}

void UMVCombatFeedbackSubsystem::Deinitialize()
{
	if (UMVHitResolverSubsystem* HitResolver = UMVHitResolverSubsystem::Get(this))
	{
		HitResolver->OnHitResolved.RemoveDynamic(this, &UMVCombatFeedbackSubsystem::HandleHitResolved);
	}

	UWorld* World = GetWorld();
	FTimerManager* TimerManager = World ? &World->GetTimerManager() : nullptr;
	if (TimerManager)
	{
		TimerManager->ClearTimer(PendingCameraShakeTimerHandle);
	}

	for (TPair<TWeakObjectPtr<AActor>, FTimerHandle>& Pair : HitStopTimerHandles)
	{
		if (TimerManager)
		{
			TimerManager->ClearTimer(Pair.Value);
		}

		if (AActor* Target = Pair.Key.Get())
		{
			Target->CustomTimeDilation = 1.0f;
		}
	}

	HitStopTimerHandles.Reset();
	PendingCameraShake = FMVPendingCameraShake();
	Definition = nullptr;

	Super::Deinitialize();
}

bool UMVCombatFeedbackSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMVCombatFeedbackSubsystem::HandleHitResolved(const FMVResolvedHitData& HitData)
{
	if (!Definition || HitData.bBlocked || HitData.Origin != EMVResolvedHitOrigin::AttackCollision)
	{
		return;
	}

	const APlayerController* LocalController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* LocalPawn = LocalController ? LocalController->GetPawn() : nullptr;
	const bool bLocalAttacker = LocalPawn && HitData.Attacker.Get() == LocalPawn;
	const bool bLocalVictim = LocalPawn && HitData.Victim.Get() == LocalPawn;

	FVector SourceLocation = HitData.HitLocation;
	if (SourceLocation.IsNearlyZero() && IsValid(HitData.Victim))
	{
		SourceLocation = HitData.Victim->GetActorLocation();
	}

	if (const FMVCombatFeedbackProfile* AttackProfile = FindProfile(ResolveAttackFeedbackTag(HitData)))
	{
		QueueCameraShake(*AttackProfile, SourceLocation, bLocalAttacker || bLocalVictim);

		if (bLocalAttacker && AttackProfile->LargeVictimHitStopDuration > 0.0f && IsLargeVictim(HitData))
		{
			StartHitStop(HitData.Attacker.Get(), AttackProfile->LargeVictimHitStopDuration, AttackProfile->LargeVictimHitStopDilation);
		}
	}

	if (bLocalVictim)
	{
		if (const FMVCombatFeedbackProfile* PlayerHitProfile = FindProfile(MVGameplayTags::Feedback_PlayerHit))
		{
			QueueCameraShake(*PlayerHitProfile, SourceLocation, true);
		}
	}
}

FGameplayTag UMVCombatFeedbackSubsystem::ResolveAttackFeedbackTag(const FMVResolvedHitData& HitData) const
{
	if (HitData.FeedbackTag.IsValid())
	{
		return HitData.FeedbackTag;
	}

	switch (HitData.HitReactionType)
	{
	// 셰이크는 공격이 지정한 분류로만 고른다. 강인도 파괴 여부는 피격자 몸 반응 기준이라 쓰지 않는다.
	case EMVActionHitReactionType::Heavy:
	case EMVActionHitReactionType::Stagger:
	case EMVActionHitReactionType::Stumble:
	case EMVActionHitReactionType::KnockDown:
	case EMVActionHitReactionType::Slamdown:
	case EMVActionHitReactionType::Trip:
	case EMVActionHitReactionType::Airborne:
	case EMVActionHitReactionType::Groggy:
		return MVGameplayTags::Feedback_Hit_Heavy;
	default:
		return MVGameplayTags::Feedback_Hit_Light;
	}
}

const FMVCombatFeedbackProfile* UMVCombatFeedbackSubsystem::FindProfile(const FGameplayTag& FeedbackTag) const
{
	return Definition && FeedbackTag.IsValid() ? Definition->Profiles.Find(FeedbackTag) : nullptr;
}

bool UMVCombatFeedbackSubsystem::IsLargeVictim(const FMVResolvedHitData& HitData) const
{
	if (!Definition || !IsValid(HitData.Victim) || Definition->LargeCharacterClasses.IsEmpty())
	{
		return false;
	}

	for (const UClass* VictimClass = HitData.Victim->GetClass(); VictimClass; VictimClass = VictimClass->GetSuperClass())
	{
		const FSoftObjectPath VictimClassPath(VictimClass);
		for (const TSoftClassPtr<AMVCharacterBase>& LargeClass : Definition->LargeCharacterClasses)
		{
			if (LargeClass.ToSoftObjectPath() == VictimClassPath)
			{
				return true;
			}
		}
	}

	return false;
}

void UMVCombatFeedbackSubsystem::QueueCameraShake(const FMVCombatFeedbackProfile& Profile, const FVector& SourceLocation, bool bLocalPlayerInvolved)
{
	if (!Profile.CameraShake)
	{
		return;
	}

	const float Attenuation = bLocalPlayerInvolved ? 1.0f : ResolveDistanceAttenuation(Profile, SourceLocation);
	const float FinalScale = Profile.ShakeScale * Attenuation;
	if (FinalScale <= KINDA_SMALL_NUMBER)
	{
		return;
	}

	const bool bReplacePending = !PendingCameraShake.bValid
		|| Profile.Priority > PendingCameraShake.Priority
		|| (Profile.Priority == PendingCameraShake.Priority && FinalScale > PendingCameraShake.Scale);
	if (!bReplacePending)
	{
		return;
	}

	PendingCameraShake.CameraShake = Profile.CameraShake;
	PendingCameraShake.Scale = FinalScale;
	PendingCameraShake.PlaySpace = Profile.ShakePlaySpace;
	PendingCameraShake.Priority = Profile.Priority;
	PendingCameraShake.bValid = true;

	UWorld* World = GetWorld();
	if (World && !World->GetTimerManager().IsTimerPending(PendingCameraShakeTimerHandle))
	{
		PendingCameraShakeTimerHandle = World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &UMVCombatFeedbackSubsystem::FlushPendingCameraShake));
	}
}

float UMVCombatFeedbackSubsystem::ResolveDistanceAttenuation(const FMVCombatFeedbackProfile& Profile, const FVector& SourceLocation) const
{
	const APlayerController* LocalController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* LocalPawn = LocalController ? LocalController->GetPawn() : nullptr;
	if (!LocalPawn)
	{
		return 0.0f;
	}

	const float Distance = FVector::Dist(LocalPawn->GetActorLocation(), SourceLocation);
	if (Distance <= Profile.InnerRadius)
	{
		return 1.0f;
	}

	if (Distance >= Profile.OuterRadius || Profile.OuterRadius <= Profile.InnerRadius)
	{
		return 0.0f;
	}

	const float Alpha = (Distance - Profile.InnerRadius) / (Profile.OuterRadius - Profile.InnerRadius);
	return FMath::Pow(1.0f - Alpha, FMath::Max(Profile.DistanceFalloffExponent, 0.01f));
}

void UMVCombatFeedbackSubsystem::FlushPendingCameraShake()
{
	const FMVPendingCameraShake Shake = PendingCameraShake;
	PendingCameraShake = FMVPendingCameraShake();

	APlayerController* LocalController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Shake.bValid || !LocalController)
	{
		return;
	}

	LocalController->ClientStartCameraShake(Shake.CameraShake, Shake.Scale, Shake.PlaySpace);
}

void UMVCombatFeedbackSubsystem::StartHitStop(AActor* Target, float Duration, float Dilation)
{
	UWorld* World = GetWorld();
	if (!IsValid(Target) || !World)
	{
		return;
	}

	Target->CustomTimeDilation = FMath::Clamp(Dilation, 0.0f, 1.0f);

	FTimerHandle& TimerHandle = HitStopTimerHandles.FindOrAdd(Target);
	World->GetTimerManager().SetTimer(
		TimerHandle,
		FTimerDelegate::CreateUObject(this, &UMVCombatFeedbackSubsystem::FinishHitStop, TWeakObjectPtr<AActor>(Target)),
		Duration,
		false);
}

void UMVCombatFeedbackSubsystem::FinishHitStop(TWeakObjectPtr<AActor> Target)
{
	HitStopTimerHandles.Remove(Target);

	if (AActor* TargetActor = Target.Get())
	{
		TargetActor->CustomTimeDilation = 1.0f;
	}
}
