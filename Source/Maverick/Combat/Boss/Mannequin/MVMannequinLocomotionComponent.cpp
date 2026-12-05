#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Animation/AnimInstance.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/SkeletalMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

UMVMannequinLocomotionComponent::UMVMannequinLocomotionComponent()
{
	static ConstructorHelpers::FClassFinder<UAnimInstance> Layer(TEXT("/Game/Characters/AnimBP/AnimLayer/ABP_PlayerOneHand"));
	LocomotionLayer = Layer.Class;
}

void UMVMannequinLocomotionComponent::BeginPlay()
{
	Super::BeginPlay();
	if (const auto* Enemy = Cast<AMVEnemy>(GetOwner()))
	{
		Enemy->GetMesh()->OnAnimInitialized.AddUniqueDynamic(this, &ThisClass::LinkPlayerLayer);
		LinkPlayerLayer();
	}
}

void UMVMannequinLocomotionComponent::LinkPlayerLayer()
{
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	USkeletalMeshComponent* Mesh = Enemy ? Enemy->GetMesh() : nullptr;
	UAnimInstance* Main = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (!Main || !LocomotionLayer || (LinkedMainInstance.Get() == Main && Mesh->GetLinkedAnimLayerInstanceByClass(LocomotionLayer))) return;
	LinkedMainInstance = Main;
	Mesh->LinkAnimClassLayers(LocomotionLayer);
}

bool UMVMannequinLocomotionComponent::ShouldWalk() const
{
	const auto* Enemy = Cast<AMVEnemy>(GetOwner());
	return Enemy && IsValid(Enemy->AttackTarget) && (bStrafeWalkRequested || (WalkDistance > 0.f
		&& FVector::DistSquared2D(Enemy->GetActorLocation(), Enemy->AttackTarget->GetActorLocation()) > FMath::Square(WalkDistance)));
}

void UMVMannequinLocomotionComponent::EndPlay(const EEndPlayReason::Type Reason)
{
	if (const auto* Enemy = Cast<AMVEnemy>(GetOwner()))
		Enemy->GetMesh()->OnAnimInitialized.RemoveDynamic(this, &ThisClass::LinkPlayerLayer);
	LinkedMainInstance.Reset();
	bStrafeWalkRequested = false;
	Super::EndPlay(Reason);
}
