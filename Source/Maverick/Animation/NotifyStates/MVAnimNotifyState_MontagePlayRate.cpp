#include "Animation/NotifyStates/MVAnimNotifyState_MontagePlayRate.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
FAnimMontageInstance* FindPlayRateMontageInstance(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation)
{
	UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Cast<UAnimMontage>(Animation);
	return AnimInstance && Montage ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
}
}

void UMVAnimNotifyState_MontagePlayRate::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	if (FAnimMontageInstance* Instance = FindPlayRateMontageInstance(MeshComp, Animation))
	{
		Instance->SetPlayRate(Instance->GetPlayRate() * PlayRateScale);
	}
}

void UMVAnimNotifyState_MontagePlayRate::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	if (FAnimMontageInstance* Instance = FindPlayRateMontageInstance(MeshComp, Animation))
	{
		Instance->SetPlayRate(Instance->GetPlayRate() / PlayRateScale);
	}
	Super::NotifyEnd(MeshComp, Animation, EventReference);
}

FString UMVAnimNotifyState_MontagePlayRate::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Play Rate x%.2f"), PlayRateScale);
}
