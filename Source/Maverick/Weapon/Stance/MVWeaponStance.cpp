#include "Components/MVWeaponComponent.h"

#include "Animation/AnimInstance.h"
#include "DataAsset/MVWeaponStanceData.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "Tags/MVGameplayTags.h"

DEFINE_LOG_CATEGORY_STATIC(LogMVWeaponStance, Log, All);

bool UMVWeaponComponent::SetActiveStance(const FGameplayTag StanceTag)
{
	if (StanceTag == ActiveStanceTag && ActiveStance)
	{
		return true;
	}

	UMVWeaponStanceData* NewStance = LoadWeaponStance(StanceTag);
	if (!NewStance)
	{
		UE_LOG(LogMVWeaponStance, Warning, TEXT("SetActiveStance failed. Owner=%s Weapon=%s Stance=%s"),
			*GetNameSafe(GetOwner()), *CurrentWeaponState.ItemTag.ToString(), *StanceTag.ToString());
		return false;
	}

	ActiveStanceTag = StanceTag;
	ActiveStance = NewStance;
	RefreshOwnerCombatBasicAttacks();
	OnActiveStanceChanged.Broadcast(ActiveStanceTag, ActiveStance);
	return true;
}

const UMVLocomotionStanceData* UMVWeaponComponent::GetActiveLocomotionStance() const
{
	return ActiveStance ? ActiveStance->LocomotionStance.Get() : nullptr;
}

void UMVWeaponComponent::ResetActiveStance()
{
	ActiveStanceTag = MVGameplayTags::Weapon_Stance_Default;
	ActiveStance = LoadWeaponStance(ActiveStanceTag);
	// 스탠스·레이어를 둘 다 쓰지 않는 무기(적 기본 맨손 등)는 스탠스 없이 둔다
	if (!ActiveStance && (!CurrentWeaponState.Stances.IsEmpty() || !CurrentWeaponState.AnimLayerClass.IsNull()))
	{
		UE_LOG(LogMVWeaponStance, Warning, TEXT("Weapon has no default stance. Owner=%s Weapon=%s"),
			*GetNameSafe(GetOwner()), *CurrentWeaponState.ItemTag.ToString());
	}
}

UMVWeaponStanceData* UMVWeaponComponent::LoadWeaponStance(const FGameplayTag StanceTag) const
{
	const TSoftObjectPtr<UMVWeaponStanceData>* Stance = CurrentWeaponState.Stances.Find(StanceTag);
	return Stance ? Stance->LoadSynchronous() : nullptr;
}

void UMVWeaponComponent::LinkWeaponAnimLayer() const
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
	if (!Mesh)
	{
		return;
	}

	const TSubclassOf<UAnimInstance> LayerClass = CurrentWeaponState.AnimLayerClass.LoadSynchronous();
	if (!LayerClass)
	{
		if (!CurrentWeaponState.Stances.IsEmpty())
		{
			UE_LOG(LogMVWeaponStance, Warning, TEXT("Weapon has stances but no anim layer. Owner=%s Weapon=%s"),
				*GetNameSafe(GetOwner()), *CurrentWeaponState.ItemTag.ToString());
		}
		return;
	}

	Mesh->LinkAnimClassLayers(LayerClass);
}
