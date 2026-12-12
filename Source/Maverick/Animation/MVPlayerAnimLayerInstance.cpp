#include "Animation/MVPlayerAnimLayerInstance.h"

#include "Components/MVWeaponComponent.h"
#include "DataAsset/MVWeaponStanceData.h"
#include "GameFramework/Actor.h"

void UMVPlayerAnimLayerInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	const AActor* OwnerActor = GetOwningActor();
	UMVWeaponComponent* WeaponComponent = OwnerActor ? OwnerActor->FindComponentByClass<UMVWeaponComponent>() : nullptr;
	if (!WeaponComponent)
	{
		return;
	}

	if (BoundWeaponComponent.Get() != WeaponComponent)
	{
		if (UMVWeaponComponent* PreviousComponent = BoundWeaponComponent.Get())
		{
			PreviousComponent->OnActiveStanceChanged.RemoveDynamic(this, &ThisClass::HandleActiveStanceChanged);
		}
		WeaponComponent->OnActiveStanceChanged.AddUniqueDynamic(this, &ThisClass::HandleActiveStanceChanged);
		BoundWeaponComponent = WeaponComponent;
	}

	ApplyWeaponStance(WeaponComponent->GetActiveStance());
}

void UMVPlayerAnimLayerInstance::NativeUninitializeAnimation()
{
	if (UMVWeaponComponent* WeaponComponent = BoundWeaponComponent.Get())
	{
		WeaponComponent->OnActiveStanceChanged.RemoveDynamic(this, &ThisClass::HandleActiveStanceChanged);
	}
	BoundWeaponComponent.Reset();

	Super::NativeUninitializeAnimation();
}

void UMVPlayerAnimLayerInstance::HandleActiveStanceChanged(FGameplayTag StanceTag, UMVWeaponStanceData* Stance)
{
	ApplyWeaponStance(Stance);
}

void UMVPlayerAnimLayerInstance::ApplyWeaponStance(const UMVWeaponStanceData* Stance)
{
	if (Stance && Stance->LocomotionStance)
	{
		ApplyLocomotionStance(Stance->LocomotionStance);
	}
}
