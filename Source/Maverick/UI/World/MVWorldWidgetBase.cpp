#include "UI/World/MVWorldWidgetBase.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

FVector UMVWorldWidgetBase::GetOverheadAnchor(const AActor& Target)
{
	const ACharacter* Character = Cast<ACharacter>(&Target);
	const UCapsuleComponent* Capsule = Character ? Character->GetCapsuleComponent() : nullptr;
	const auto* CharacterDefaults = Character ? Character->GetClass()->GetDefaultObject<ACharacter>() : nullptr;
	const UCapsuleComponent* DefaultCapsule = CharacterDefaults ? CharacterDefaults->GetCapsuleComponent() : nullptr;
	if (Capsule && DefaultCapsule)
	{
		static const FName CarcassHeadBone(TEXT("Bip001-Head"));
		const USkeletalMeshComponent* Mesh = Character->GetMesh();
		const bool bUsesCarcassSkeleton = Mesh && Mesh->GetBoneIndex(CarcassHeadBone) != INDEX_NONE;
		// Keep the authored Carcass clearance while using the standing capsule as the height reference.
		const double Clearance = bUsesCarcassSkeleton ? 146.0 : 55.0;
		const double Height = (DefaultCapsule->GetUnscaledCapsuleHalfHeight() + Clearance) * Capsule->GetShapeScale();
		return Target.GetActorLocation() + FVector(0.0, 0.0, Height);
	}

	return Target.GetActorLocation() + FVector(0.0, 0.0, Target.GetSimpleCollisionHalfHeight() + 55.0);
}
