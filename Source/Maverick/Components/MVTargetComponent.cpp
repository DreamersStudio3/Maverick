#include "Components/MVTargetComponent.h"

#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"

UMVTargetComponent::UMVTargetComponent()
{
	FocusPointType = ETargetFocusPointType::Custom;
}

FVector UMVTargetComponent::GetCustomFocusPoint_Implementation(const ULockOnTargetComponent* Instigator) const
{
	const AActor* Owner = GetOwner();
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	const USkinnedAsset* Asset = Mesh ? Mesh->GetSkinnedAsset() : nullptr;
	if (Asset)
	{
		const FReferenceSkeleton& RefSkeleton = Asset->GetRefSkeleton();
		for (const FName BoneName : FocusBoneCandidates)
		{
			const int32 BoneIndex = RefSkeleton.FindBoneIndex(BoneName);
			if (BoneIndex != INDEX_NONE)
			{
				const FTransform RefPose = FAnimationRuntime::GetComponentSpaceTransformRefPose(RefSkeleton, BoneIndex);
				return Mesh->GetComponentTransform().TransformPosition(RefPose.GetLocation());
			}
		}
	}
	return Owner ? Owner->GetActorLocation() : FVector::ZeroVector;
}
