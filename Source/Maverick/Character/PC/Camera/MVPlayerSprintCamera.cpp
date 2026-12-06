#include "Character/PC/Camera/MVPlayerSprintCamera.h"

#include "Character/PC/MVPlayerCharacter.h"
#include "GameFramework/SpringArmComponent.h"
#include "LockOnTargetComponent.h"

UWorld* UMVPlayerSprintCamera::GetWorld() const
{
	const AMVPlayerCharacter* Owner = OwnerCharacter.Get();
	return Owner ? Owner->GetWorld() : nullptr;
}

void UMVPlayerSprintCamera::Initialize(AMVPlayerCharacter& InOwnerCharacter)
{
	OwnerCharacter = &InOwnerCharacter;
	SpringArm = InOwnerCharacter.FindComponentByClass<USpringArmComponent>();
	LockOnTargetComponent = InOwnerCharacter.FindComponentByClass<ULockOnTargetComponent>();
	SprintLagAlpha = 0.0f;

	if (const USpringArmComponent* Arm = SpringArm.Get())
	{
		bBaseEnableCameraLag = Arm->bEnableCameraLag;
		BaseCameraLagSpeed = Arm->CameraLagSpeed;
		BaseCameraLagMaxDistance = Arm->CameraLagMaxDistance;
	}
}

void UMVPlayerSprintCamera::Deinitialize()
{
	SprintLagAlpha = 0.0f;
	ApplySprintLag();

	OwnerCharacter.Reset();
	SpringArm.Reset();
	LockOnTargetComponent.Reset();
}

void UMVPlayerSprintCamera::Tick(const float DeltaTime)
{
	if (!SpringArm.IsValid() || DeltaTime <= 0.0f)
	{
		return;
	}

	const bool bShouldApply = ShouldApplySprintLag();
	const float TargetAlpha = bShouldApply ? 1.0f : 0.0f;
	const float BlendSpeed = bShouldApply ? SprintLagBlendInSpeed : SprintLagBlendOutSpeed;
	const float PreviousAlpha = SprintLagAlpha;
	SprintLagAlpha = FMath::FInterpConstantTo(SprintLagAlpha, TargetAlpha, DeltaTime, BlendSpeed);

	if (!FMath::IsNearlyEqual(PreviousAlpha, SprintLagAlpha) || SprintLagAlpha > 0.0f)
	{
		ApplySprintLag();
	}
}

bool UMVPlayerSprintCamera::ShouldApplySprintLag() const
{
	const AMVPlayerCharacter* Owner = OwnerCharacter.Get();
	if (!bEnableSprintCameraLag || !Owner)
	{
		return false;
	}

	if (Owner->Gait != EGait::Sprinting || !Owner->bHasMovementInput)
	{
		return false;
	}

	const ULockOnTargetComponent* LockOn = LockOnTargetComponent.Get();
	return bApplyWhileLockedOn || !LockOn || !LockOn->IsTargetLocked();
}

void UMVPlayerSprintCamera::ApplySprintLag()
{
	USpringArmComponent* Arm = SpringArm.Get();
	if (!Arm)
	{
		return;
	}

	if (SprintLagAlpha <= 0.0f)
	{
		Arm->bEnableCameraLag = bBaseEnableCameraLag;
		Arm->CameraLagSpeed = BaseCameraLagSpeed;
		Arm->CameraLagMaxDistance = BaseCameraLagMaxDistance;
		return;
	}

	Arm->bEnableCameraLag = true;
	Arm->CameraLagSpeed = FMath::Lerp(BaseCameraLagSpeed, SprintCameraLagSpeed, SprintLagAlpha);

	// SpringArm의 MaxDistance 0은 무제한이므로 질주 거리 제한은 보간 없이 바로 적용한다.
	if (SprintCameraLagMaxDistance <= 0.0f)
	{
		Arm->CameraLagMaxDistance = BaseCameraLagMaxDistance;
	}
	else if (BaseCameraLagMaxDistance <= 0.0f)
	{
		Arm->CameraLagMaxDistance = SprintCameraLagMaxDistance;
	}
	else
	{
		Arm->CameraLagMaxDistance = FMath::Lerp(BaseCameraLagMaxDistance, SprintCameraLagMaxDistance, SprintLagAlpha);
	}
}
