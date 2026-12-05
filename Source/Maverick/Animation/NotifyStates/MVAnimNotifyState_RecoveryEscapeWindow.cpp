#include "Animation/NotifyStates/MVAnimNotifyState_RecoveryEscapeWindow.h"

#include "Components/MVInputManagerComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
UMVInputManagerComponent* FindRecoveryEscapeInputManagerComponent(const USkeletalMeshComponent* MeshComp)
{
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	return Owner ? Owner->FindComponentByClass<UMVInputManagerComponent>() : nullptr;
}
}

void UMVAnimNotifyState_RecoveryEscapeWindow::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s NotifyBegin Anim=%s Duration=%.3f"),
		GFrameCounter, *GetNameSafe(MeshComp ? MeshComp->GetOwner() : nullptr), *GetNameSafe(Animation), TotalDuration);

	if (UMVInputManagerComponent* InputManager = FindRecoveryEscapeInputManagerComponent(MeshComp))
	{
		InputManager->BeginRecoveryEscapeWindow();
	}
}

void UMVAnimNotifyState_RecoveryEscapeWindow::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s NotifyEnd Anim=%s"),
		GFrameCounter, *GetNameSafe(MeshComp ? MeshComp->GetOwner() : nullptr), *GetNameSafe(Animation));

	if (UMVInputManagerComponent* InputManager = FindRecoveryEscapeInputManagerComponent(MeshComp))
	{
		InputManager->EndRecoveryEscapeWindow();
	}
}

FString UMVAnimNotifyState_RecoveryEscapeWindow::GetNotifyName_Implementation() const
{
	return TEXT("Recovery Escape Window");
}
