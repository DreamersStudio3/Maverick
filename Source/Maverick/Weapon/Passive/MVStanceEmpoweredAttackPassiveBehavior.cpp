#include "Weapon/Passive/MVStanceEmpoweredAttackPassiveBehavior.h"

#include "Character/MVCharacterBase.h"
#include "Combat/Common/MVAbilityBase.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/MVWeaponComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Tags/MVGameplayTags.h"
#include "TimerManager.h"
#include "Weapon/Passive/Common/MVWeaponPassiveConditions.h"

DEFINE_LOG_CATEGORY_STATIC(LogMVStanceEmpoweredPassive, Log, All);

void UMVStanceEmpoweredAttackPassiveBehavior::OnApplied_Implementation(const FMVStatusEffectInstance& Instance)
{
	if (Instance.Handle != GetEffectHandle() || BoundCombatComponent.IsValid())
	{
		return;
	}

	AMVCharacterBase* Owner = MVWeaponPassiveConditions::ResolveOwner(*this);
	UMVCombatComponent* Combat = IsValid(Owner) ? Owner->CombatComponent.Get() : nullptr;
	UMVWeaponComponent* Weapon = IsValid(Owner) ? Owner->WeaponComponent.Get() : nullptr;
	if (!IsValid(Combat) || Instance.SourceActor.Get() != Owner)
	{
		return;
	}

	BoundCombatComponent = Combat;
	BoundWeaponComponent = Weapon;
	OutgoingDamageDelegateHandle = Combat->OnModifyOutgoingAttackDamage.AddUObject(
		this, &UMVStanceEmpoweredAttackPassiveBehavior::HandleOutgoingAttackDamage);
	AbilityEndedDelegateHandle = Combat->OnAttackAbilityEnded.AddUObject(
		this, &UMVStanceEmpoweredAttackPassiveBehavior::HandleAttackAbilityEnded);
	Combat->OnValidatedAttackHitAfterDamage.AddUniqueDynamic(
		this, &UMVStanceEmpoweredAttackPassiveBehavior::HandleAttackHitAfterDamage);

	StartCooldown(CooldownSeconds);
}

void UMVStanceEmpoweredAttackPassiveBehavior::OnRemoved_Implementation(
	const FMVStatusEffectInstance& /*Instance*/, EMVStatusEffectRemovalReason /*RemovalReason*/)
{
	if (UMVCombatComponent* Combat = BoundCombatComponent.Get())
	{
		Combat->OnModifyOutgoingAttackDamage.Remove(OutgoingDamageDelegateHandle);
		Combat->OnAttackAbilityEnded.Remove(AbilityEndedDelegateHandle);
		Combat->OnValidatedAttackHitAfterDamage.RemoveDynamic(
			this, &UMVStanceEmpoweredAttackPassiveBehavior::HandleAttackHitAfterDamage);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(CooldownTimerHandle);
		World->GetTimerManager().ClearAllTimersForObject(this);
	}
	if (bReady)
	{
		RestoreDefaultStance();
	}

	OutgoingDamageDelegateHandle.Reset();
	AbilityEndedDelegateHandle.Reset();
	BoundCombatComponent.Reset();
	BoundWeaponComponent.Reset();
	bReady = false;
	bReadyPending = false;
	EmpoweredAttackInstanceId = INDEX_NONE;
	LastCooldownReducedAttackInstanceId = INDEX_NONE;
	PendingHeal = 0.0f;
}

bool UMVStanceEmpoweredAttackPassiveBehavior::IsOwnerAttacking() const
{
	const UMVCombatComponent* Combat = BoundCombatComponent.Get();
	const UMVAbilityBase* Current = IsValid(Combat) ? Combat->CurrentAbilityInstance.Get() : nullptr;
	return IsValid(Current) && Current->bAbilityActive;
}

bool UMVStanceEmpoweredAttackPassiveBehavior::IsOwnerHit(const FMVResolvedHitData& HitData) const
{
	const AMVCharacterBase* Owner = MVWeaponPassiveConditions::ResolveOwner(*this);
	const UMVCombatComponent* Combat = BoundCombatComponent.Get();
	return IsValid(Owner)
		&& IsValid(Combat)
		&& HitData.Origin == EMVResolvedHitOrigin::AttackCollision
		&& HitData.Attacker.Get() == Owner
		&& IsValid(HitData.Victim.Get())
		&& Combat->IsAttackFromCurrentPassiveActivation(HitData);
}

void UMVStanceEmpoweredAttackPassiveBehavior::HandleOutgoingAttackDamage(
	const FMVResolvedHitData& HitData, float& InOutDamage)
{
	const UMVCombatComponent* Combat = BoundCombatComponent.Get();
	if (!bReady || !IsOwnerHit(HitData)
		|| (EmpoweredAttackInstanceId != INDEX_NONE && EmpoweredAttackInstanceId != HitData.AttackInstanceId)
		|| !Combat->IsBasicAttackAbility(Combat->CurrentAbilityInstance.Get()))
	{
		return;
	}

	const UMVStatComponent* VictimStats = HitData.Victim->StatComponent.Get();
	if (!IsValid(VictimStats) || VictimStats->IsDead() || !FMath::IsFinite(VictimStats->MaxHP))
	{
		return;
	}

	const float BonusDamage = FMath::Max(0.0f, VictimStats->MaxHP * BonusDamageMaxHPRatio);
	if (!FMath::IsFinite(InOutDamage + BonusDamage))
	{
		return;
	}

	InOutDamage += BonusDamage;
	EmpoweredAttackInstanceId = HitData.AttackInstanceId;
	PendingHeal += BonusDamage * FMath::Max(0.0f, HealRatioOfBonusDamage);
	UE_LOG(LogMVStanceEmpoweredPassive, Log, TEXT("Empowered hit. Victim=%s Bonus=%.1f Attack=%d"),
		*GetNameSafe(HitData.Victim.Get()), BonusDamage, HitData.AttackInstanceId);
}

void UMVStanceEmpoweredAttackPassiveBehavior::HandleAttackHitAfterDamage(
	const FMVResolvedHitData& HitData, UMVAbilityBase* Ability)
{
	if (!IsOwnerHit(HitData))
	{
		return;
	}

	if (bReady)
	{
		if (EmpoweredAttackInstanceId == INDEX_NONE || HitData.AttackInstanceId != EmpoweredAttackInstanceId)
		{
			return;
		}
		if (EmpoweredHitSound && HitData.FinalDamage > 0.0f)
		{
			UGameplayStatics::PlaySoundAtLocation(HitData.Victim.Get(), EmpoweredHitSound, HitData.HitLocation);
		}
		if (PendingHeal > 0.0f)
		{
			AMVCharacterBase* Owner = MVWeaponPassiveConditions::ResolveOwner(*this);
			if (UMVStatComponent* Stats = IsValid(Owner) ? Owner->StatComponent.Get() : nullptr)
			{
				Stats->RecoverHP(PendingHeal);
				UE_LOG(LogMVStanceEmpoweredPassive, Log, TEXT("Empowered heal. Amount=%.1f"), PendingHeal);
			}
			PendingHeal = 0.0f;
		}
		return;
	}

	if (HitData.AttackInstanceId == LastCooldownReducedAttackInstanceId)
	{
		return;
	}

	LastCooldownReducedAttackInstanceId = HitData.AttackInstanceId;
	const UMVCombatComponent* Combat = BoundCombatComponent.Get();
	ReduceCooldown(Combat->IsBasicAttackAbility(Ability) ? BasicAttackHitCooldownReduction : SkillHitCooldownReduction);
}

void UMVStanceEmpoweredAttackPassiveBehavior::HandleAttackAbilityEnded(const UMVAbilityBase* EndedAbility)
{
	if (bReadyPending)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().SetTimerForNextTick(
				FTimerDelegate::CreateUObject(this, &UMVStanceEmpoweredAttackPassiveBehavior::BecomeReady));
		}
		return;
	}

	if (!bReady || EmpoweredAttackInstanceId == INDEX_NONE
		|| !IsValid(EndedAbility) || EndedAbility->GetAttackInstanceId() != EmpoweredAttackInstanceId)
	{
		return;
	}

	// Ability 종료 처리 중에 평타 맵을 다시 만들지 않도록 다음 틱에 복귀한다
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimerForNextTick(
			FTimerDelegate::CreateUObject(this, &UMVStanceEmpoweredAttackPassiveBehavior::ConsumeEmpoweredAttack));
	}
}

bool UMVStanceEmpoweredAttackPassiveBehavior::GetCooldownDisplay(float& OutRemaining, float& OutDuration) const
{
	const UWorld* World = GetWorld();
	OutDuration = CooldownSeconds;
	OutRemaining = World && !bReady && !bReadyPending && World->GetTimerManager().IsTimerActive(CooldownTimerHandle)
		? FMath::Clamp(World->GetTimerManager().GetTimerRemaining(CooldownTimerHandle), 0.0f, CooldownSeconds)
		: 0.0f;
	return true;
}

void UMVStanceEmpoweredAttackPassiveBehavior::StartCooldown(const float Seconds)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	if (Seconds <= KINDA_SMALL_NUMBER)
	{
		World->GetTimerManager().ClearTimer(CooldownTimerHandle);
		BecomeReady();
		return;
	}

	World->GetTimerManager().SetTimer(
		CooldownTimerHandle, this, &UMVStanceEmpoweredAttackPassiveBehavior::BecomeReady, Seconds, false);
}

void UMVStanceEmpoweredAttackPassiveBehavior::ReduceCooldown(const float Seconds)
{
	UWorld* World = GetWorld();
	if (!World || Seconds <= 0.0f || !World->GetTimerManager().IsTimerActive(CooldownTimerHandle))
	{
		return;
	}

	const float Remaining = World->GetTimerManager().GetTimerRemaining(CooldownTimerHandle);
	UE_LOG(LogMVStanceEmpoweredPassive, Log, TEXT("Cooldown reduced. Remaining=%.1f -> %.1f"),
		Remaining, FMath::Max(0.0f, Remaining - Seconds));
	StartCooldown(Remaining - Seconds);
}

void UMVStanceEmpoweredAttackPassiveBehavior::BecomeReady()
{
	if (bReady || !BoundCombatComponent.IsValid())
	{
		return;
	}

	// 공격 도중 평타 맵을 다시 만들지 않도록 진행 중 공격이 끝난 뒤 전환한다
	bReadyPending = IsOwnerAttacking();
	if (!bReadyPending)
	{
		EnterReadyStance();
	}
}

void UMVStanceEmpoweredAttackPassiveBehavior::EnterReadyStance()
{
	bReady = true;
	EmpoweredAttackInstanceId = INDEX_NONE;
	PendingHeal = 0.0f;
	UMVWeaponComponent* Weapon = BoundWeaponComponent.Get();
	const bool bStanceChanged = ReadyStanceTag.IsValid() && IsValid(Weapon) && Weapon->SetActiveStance(ReadyStanceTag);
	if (bStanceChanged && ReadySound)
	{
		UGameplayStatics::PlaySoundAtLocation(Weapon, ReadySound, Weapon->GetOwner()->GetActorLocation());
	}
	UE_LOG(LogMVStanceEmpoweredPassive, Log, TEXT("Ready. Stance=%s Changed=%d"),
		*ReadyStanceTag.ToString(), bStanceChanged ? 1 : 0);
}

void UMVStanceEmpoweredAttackPassiveBehavior::ConsumeEmpoweredAttack()
{
	if (!bReady || !BoundCombatComponent.IsValid())
	{
		return;
	}

	bReady = false;
	EmpoweredAttackInstanceId = INDEX_NONE;
	LastCooldownReducedAttackInstanceId = INDEX_NONE;
	PendingHeal = 0.0f;
	RestoreDefaultStance();
	StartCooldown(CooldownSeconds);
	UE_LOG(LogMVStanceEmpoweredPassive, Log, TEXT("Consumed. Cooldown=%.1f"), CooldownSeconds);
}

void UMVStanceEmpoweredAttackPassiveBehavior::RestoreDefaultStance() const
{
	UMVWeaponComponent* Weapon = BoundWeaponComponent.Get();
	if (IsValid(Weapon) && ReadyStanceTag.IsValid() && Weapon->GetActiveStanceTag() == ReadyStanceTag)
	{
		Weapon->SetActiveStance(MVGameplayTags::Weapon_Stance_Default);
	}
}
