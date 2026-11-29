// Fill out your copyright notice in the Description page of Project Settings.


#include "Animation/MVAnimInstanceBase.h"

#include "Character/MVCharacterBase.h"
#include "Components/MVActionComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "KismetAnimationLibrary.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace MVAnimInstanceCycle
{
	// 대각 구간(FR/FL, BR/BL)은 F/B 클립으로 대체하므로 F/B 경계를 8방향 측면 경계(67.5°/112.5°)에 맞춘다.
	// 워핑 최대각은 경계 + 히스테리시스이며 Orientation Warping의 LocomotionAngleDeltaThreshold(75°)보다 작아야 한다.
	constexpr float CardinalFrontBoundaryDegrees = 67.5f;
	constexpr float CardinalBackBoundaryDegrees = 112.5f;
	constexpr float CardinalDeadZoneDegrees = 5.0f;

	// 질주 반전 블렌드 아웃 후 최고 속도까지 오르는 시간. 짧으면 캡슐이 회전 끝 포즈보다 먼저 튀어나가 보임
	constexpr float SprintPivotRecoveryRampSeconds = 0.35f;

	ELocomotionDirection ResolveAnimCycleCardinalDirection(const float MoveDirectionAngle, const ELocomotionDirection CurrentDirection)
	{
		const float AbsAngle = FMath::Abs(MoveDirectionAngle);

		switch (CurrentDirection)
		{
		case ELocomotionDirection::F:
			if (AbsAngle <= CardinalFrontBoundaryDegrees + CardinalDeadZoneDegrees)
			{
				return ELocomotionDirection::F;
			}
			break;
		case ELocomotionDirection::B:
			if (AbsAngle >= CardinalBackBoundaryDegrees - CardinalDeadZoneDegrees)
			{
				return ELocomotionDirection::B;
			}
			break;
		case ELocomotionDirection::R:
			if (MoveDirectionAngle >= CardinalFrontBoundaryDegrees - CardinalDeadZoneDegrees
				&& MoveDirectionAngle <= CardinalBackBoundaryDegrees + CardinalDeadZoneDegrees)
			{
				return ELocomotionDirection::R;
			}
			break;
		case ELocomotionDirection::L:
			if (MoveDirectionAngle <= -CardinalFrontBoundaryDegrees + CardinalDeadZoneDegrees
				&& MoveDirectionAngle >= -CardinalBackBoundaryDegrees - CardinalDeadZoneDegrees)
			{
				return ELocomotionDirection::L;
			}
			break;
		default:
			break;
		}

		if (AbsAngle <= CardinalFrontBoundaryDegrees)
		{
			return ELocomotionDirection::F;
		}

		if (AbsAngle >= CardinalBackBoundaryDegrees)
		{
			return ELocomotionDirection::B;
		}

		return MoveDirectionAngle > 0.0f ? ELocomotionDirection::R : ELocomotionDirection::L;
	}
}

void UMVAnimInstanceBase::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	APawn* Owner = TryGetPawnOwner();

	if (!Owner)
	{
		return;
	}

	Character = Cast<AMVCharacterBase>(Owner);
	CharcterMovementComponent = Character->GetCharacterMovement();
}

void UMVAnimInstanceBase::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (Character == nullptr)
	{
		APawn* Owner = TryGetPawnOwner();

		if (!Owner)
		{
			return;
		}

		Character = Cast<AMVCharacterBase>(Owner);
		CharcterMovementComponent = Character->GetCharacterMovement();

		return;
	}

	ReceiveCharacterData();
	ApplyPendingSprintPivotVelocity(DeltaSeconds);
	GetLocationData(DeltaSeconds);
	GetVelocityData();
	GetRotationData(DeltaSeconds);
	GetAccelerationData(DeltaSeconds);
	GetCharacterStateData();
	CalculatePivotState();
	UpdateCycleCardinalDirection();
	LatchStopEntrySnapshot();
}

void UMVAnimInstanceBase::LatchStopEntrySnapshot()
{
	const bool bAccelerating = IsAccelerating;
	if (bWasAccelerating && !bAccelerating)
	{
		StopEntryGroundSpeed = GroundSpeed;
		StopEntryMovingDirection = MovingDirection;
		StopEntryGait = CurrentGait;
		bStopEntryStrafing = CharacterInputState.WantsToStrafe || CharacterInputState.WantsToAim;
	}
	bWasAccelerating = bAccelerating;
}

void UMVAnimInstanceBase::ReceiveCharacterData()
{
	IncomingGait = Character->Gait;
	CharacterInputState = Character->CharacterInputState;
	LocomotionDirection = Character->LocomotionDirection;
	LocomotionDirectionFromAcceleration = Character->LocomotionDirectionFromAcceleration;
	bIsFalling = CharcterMovementComponent->IsFalling();
	bActionRunning = Character->ActionComponent && Character->ActionComponent->IsActionRunning();

}

void UMVAnimInstanceBase::GetLocationData(float DeltaTime)
{
	PreviousWorldLocation = CurrentWorldLocation;
	CurrentWorldLocation = Character->GetActorLocation();

	LocationDelta = (CurrentWorldLocation - PreviousWorldLocation).Length();
	DisplacementSpeed = UKismetMathLibrary::SafeDivide(LocationDelta, DeltaTime);
}

void UMVAnimInstanceBase::GetVelocityData()
{
	PreviousVelocity = Velocity;
	Velocity = CharcterMovementComponent->Velocity;
	if (bIsFalling)
	{
		FallSpeed = Velocity.Z;
	}

	bHasVelocity2D = !UKismetMathLibrary::NearlyEqual_FloatFloat(FVector(Velocity.X, Velocity.Y, 0.0f).SquaredLength(), 0.0f, 0.01);

	GroundSpeed = FVector(Velocity.X, Velocity.Y, 0.0f).Length();
	MovingDirection = Character->CharacterMoveDirectionAngle;
	MovingDirectionFromAcceleration = Character->CharacterMoveDirectionAngleFromAcceleration;
}

void UMVAnimInstanceBase::GetRotationData(float DeltaTime)
{
	ActorRotation = Character->GetActorRotation();
	
	PreActorYaw = ActorYaw;
	ActorYaw = ActorRotation.Yaw;
	ActorYawDelta = ActorYaw - PreActorYaw;

	float DividedAngle = UKismetMathLibrary::SafeDivide(ActorYawDelta, DeltaTime) * 0.25f;
	float Multiplier = 1.0f;
	if (FMath::Abs(MovingDirection) > 125)
	{
		Multiplier *= -1;
	}
	LeanAngle = UKismetMathLibrary::ClampAngle(DividedAngle, -90, 90) * Multiplier;

	FRotator DeltaRot = (Character->GetBaseAimRotation() - ActorRotation).GetNormalized();
	CharacterLookDirectionPitch = DeltaRot.Pitch;
	CharacterLookDirectionYaw = DeltaRot.Yaw;


}

void UMVAnimInstanceBase::GetAccelerationData(float DeltaTime)
{
	CurrentAcceleration = CharcterMovementComponent->GetCurrentAcceleration();
	PreviousAcceleration2D = CurrentAcceleration2D;
	CurrentAcceleration2D = FVector(CurrentAcceleration.X, CurrentAcceleration.Y, 0.0f);
	
	IsAccelerating = !UKismetMathLibrary::NearlyEqual_FloatFloat(CurrentAcceleration2D.SquaredLength(), 0.0f, 0.01f);

	// Relative Acceleration Missed (Optional)
	if (DeltaTime <= 0)
	{
		return;
	}
	FVector PhysicalAcceleration = (FVector(Velocity.X, Velocity.Y, 0.0f) - FVector(PreviousVelocity.X, PreviousVelocity.Y, 0.0f)) / DeltaTime;
	float ValueMultiplier;
	switch (CurrentGait)
	{
	case EGait::Walking:
		ValueMultiplier = 0.5f;
		break;
	case EGait::Running:
		ValueMultiplier = 0.7f;
		break;
	case EGait::Sprinting:
		ValueMultiplier = 1.0f;
		break;
	default:
		ValueMultiplier = 0.0f;
		break;
	}
	float MaxAccelerationSize;

	if (IsAccelerating)
	{
		MaxAccelerationSize = CharcterMovementComponent->GetMaxAcceleration();
	}
	else
	{
		MaxAccelerationSize = CharcterMovementComponent->GetMaxBrakingDeceleration();
	}

	if (MaxAccelerationSize > 0)
	{
		FVector ClampedPhysicalAcceleration = UKismetMathLibrary::Vector_ClampSizeMax(PhysicalAcceleration, MaxAccelerationSize);
		FVector UnrotatedVector = UKismetMathLibrary::Quat_UnrotateVector(ActorRotation.Quaternion(), (ClampedPhysicalAcceleration / MaxAccelerationSize));
		RelativeAcceleration = UnrotatedVector * ValueMultiplier;
		return;
	}
	else
	{
		RelativeAcceleration = FVector(0.0f, 0.0f, 0.0f);
		return;
	}

}

void UMVAnimInstanceBase::GetCharacterStateData()
{
	PreviousGait = CurrentGait;
	CurrentGait = IncomingGait;

	bGaitChanged = (CurrentGait != PreviousGait);
}

void UMVAnimInstanceBase::CalculatePivotState()
{
	// 걷기·달리기 방향 전환은 Cycle 관성 블렌드로 처리하고, 피벗 상태는 질주 반전에만 사용한다.
	if (bActionRunning || CurrentGait != EGait::Sprinting)
	{
		IsPivot = false;
		return;
	}

	FVector Acceleration2D = CurrentAcceleration.GetSafeNormal2D();
	FVector Velocity2D = Velocity.GetSafeNormal2D();

	if (Acceleration2D.IsNearlyZero() || Velocity2D.IsNearlyZero())
	{
		IsPivot = false;
		return;
	}
	
	float PivotDotValue = FVector::DotProduct(Acceleration2D, Velocity2D);

	IsPivot = PivotDotValue < -0.5f;
}

void UMVAnimInstanceBase::UpdateCycleCardinalDirection()
{
	CycleCardinalDirection = MVAnimInstanceCycle::ResolveAnimCycleCardinalDirection(MovingDirection, CycleCardinalDirection);
}

const UMVAnimInstanceBase* UMVAnimInstanceBase::ResolveMainAnimInstance(const UAnimInstance* LayerInstance)
{
	const USkeletalMeshComponent* MeshComponent = LayerInstance ? LayerInstance->GetOwningComponent() : nullptr;
	return MeshComponent ? Cast<UMVAnimInstanceBase>(MeshComponent->GetAnimInstance()) : nullptr;
}

UAnimSequence* UMVAnimInstanceBase::SelectLayerRunStopSequence(
	const UAnimInstance* LayerInstance,
	UAnimSequence* F,
	UAnimSequence* B,
	UAnimSequence* L,
	UAnimSequence* R,
	bool& bUseRunStop)
{
	// ABP_PlayerAnimLayerBase Stop State의 Pre-Stop → SprintStop 조건(속도 > 400, 락온 아님)과 겹치지 않게 맞춘다.
	constexpr float RunStopSprintSpeedThreshold = 400.0f;

	bUseRunStop = false;
	const UMVAnimInstanceBase* MainInstance = ResolveMainAnimInstance(LayerInstance);
	if (!MainInstance || MainInstance->StopEntryGait == EGait::Walking)
	{
		return nullptr;
	}

	if (!MainInstance->bStopEntryStrafing && MainInstance->StopEntryGroundSpeed > RunStopSprintSpeedThreshold)
	{
		return nullptr;
	}

	const float EntryDirection = MainInstance->StopEntryMovingDirection;
	const float AbsAngle = FMath::Abs(EntryDirection);
	UAnimSequence* DirectionSequence = AbsAngle <= 45.0f ? F
		: AbsAngle >= 135.0f ? B
		: EntryDirection > 0.0f ? R : L;

	UAnimSequence* Selected = DirectionSequence ? DirectionSequence : F;
	bUseRunStop = Selected != nullptr;
	return Selected;
}

float UMVAnimInstanceBase::GetLayerMovingDirection(const UAnimInstance* LayerInstance)
{
	const UMVAnimInstanceBase* MainInstance = ResolveMainAnimInstance(LayerInstance);
	return MainInstance ? MainInstance->MovingDirection : 0.0f;
}

UAnimSequence* UMVAnimInstanceBase::SelectLayerCycleSequence(
	const UAnimInstance* LayerInstance,
	UAnimSequence* F,
	UAnimSequence* FR,
	UAnimSequence* R,
	UAnimSequence* BR,
	UAnimSequence* B,
	UAnimSequence* BL,
	UAnimSequence* L,
	UAnimSequence* FL)
{
	const UMVAnimInstanceBase* MainInstance = ResolveMainAnimInstance(LayerInstance);
	if (!MainInstance)
	{
		return F;
	}

	UAnimSequence* const Slots[] = { F, FR, R, BR, B, BL, L, FL };
	static_assert(UE_ARRAY_COUNT(Slots) == static_cast<int32>(ELocomotionDirection::FL) + 1, "Cycle slots must match ELocomotionDirection");

	if (UAnimSequence* DirectionSequence = Slots[static_cast<int32>(MainInstance->LocomotionDirection)])
	{
		return DirectionSequence;
	}

	if (UAnimSequence* CardinalSequence = Slots[static_cast<int32>(MainInstance->CycleCardinalDirection)])
	{
		return CardinalSequence;
	}

	return F;
}

void UMVAnimInstanceBase::UpdateSprintPivotMontage(UAnimMontage* PivotMontage, const float BlendOutTime, const float FacingDotThreshold, const float MinPlayTime)
{
	if (!Character || !PivotMontage || !Montage_IsPlaying(PivotMontage) || !Character->bHasMovementInput)
	{
		return;
	}

	if (Montage_GetPosition(PivotMontage) < MinPlayTime)
	{
		return;
	}

	const FVector Acceleration2D = CurrentAcceleration.GetSafeNormal2D();
	const FVector Forward2D = Character->GetActorForwardVector().GetSafeNormal2D();
	if (Acceleration2D.IsNearlyZero() || FVector::DotProduct(Acceleration2D, Forward2D) < FacingDotThreshold)
	{
		return;
	}

	// 블렌드 아웃 중 몽타주 루트 모션이 CharacterMovement 속도를 덮어쓰지 않도록 이 인스턴스의 루트 모션을 끈다.
	// 인스턴스는 정지 후 해제되므로 Pop은 필요 없다.
	if (FAnimMontageInstance* PivotMontageInstance = GetActiveInstanceForMontage(PivotMontage))
	{
		PivotMontageInstance->PushDisableRootMotion();
	}
	// 정지에 가까운 회전 끝 포즈와 질주 Cycle의 크로스 블렌드는 최고 속도 캡슐 위에서 발 밀림으로 보이므로
	// ABP_Base의 DefaultSlot 뒤 Inertialization 노드로 넘긴다.
	FMontageBlendSettings BlendOutSettings(BlendOutTime);
	BlendOutSettings.BlendMode = EMontageBlendMode::Inertialization;
	Montage_StopWithBlendSettings(BlendOutSettings, PivotMontage);

	// 반전 몽타주가 감속을 대신했으므로 CharacterMovement 기본 가속보다 빠르게 질주 최고 속도로 복귀한다.
	// 이번 프레임 속도는 이미 추출된 몽타주 루트 모션이 덮어쓰므로 다음 갱신부터 SprintPivotRecoveryRampSeconds 동안 램프로 올린다.
	bPendingSprintPivotVelocity = true;
	PendingSprintPivotDirection = Acceleration2D;
	SprintPivotRampDuration = FMath::Max(BlendOutTime, MVAnimInstanceCycle::SprintPivotRecoveryRampSeconds);
}

void UMVAnimInstanceBase::ApplyPendingSprintPivotVelocity(const float DeltaSeconds)
{
	if (bPendingSprintPivotVelocity)
	{
		// 블렌드 아웃 다음 갱신에서 가속 램프 시작. 즉시 최고 속도는 회전 끝 포즈보다 캡슐이 먼저 튀어나가 보임
		bPendingSprintPivotVelocity = false;
		SprintPivotRampElapsed = 0.0f;
		SprintPivotRampStartSpeed = CharcterMovementComponent ? CharcterMovementComponent->Velocity.Size2D() : 0.0f;
	}

	if (SprintPivotRampElapsed < 0.0f)
	{
		return;
	}

	if (!Character || !CharcterMovementComponent || !Character->bHasMovementInput || CurrentGait != EGait::Sprinting)
	{
		SprintPivotRampElapsed = -1.0f;
		return;
	}

	SprintPivotRampElapsed += DeltaSeconds;
	const float Alpha = SprintPivotRampDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(SprintPivotRampElapsed / SprintPivotRampDuration, 0.0f, 1.0f)
		: 1.0f;
	const float MaxSpeed = CharcterMovementComponent->GetMaxSpeed();
	const float TargetSpeed = FMath::Max(
		CharcterMovementComponent->Velocity.Size2D(),
		FMath::Lerp(SprintPivotRampStartSpeed, MaxSpeed, FMath::SmoothStep(0.0f, 1.0f, Alpha)));
	const FVector Direction = CharcterMovementComponent->GetCurrentAcceleration().GetSafeNormal2D();
	const FVector MoveDirection = Direction.IsNearlyZero() ? PendingSprintPivotDirection : Direction;
	CharcterMovementComponent->Velocity = MoveDirection * TargetSpeed + FVector(0.0f, 0.0f, CharcterMovementComponent->Velocity.Z);

	if (Alpha >= 1.0f)
	{
		SprintPivotRampElapsed = -1.0f;
	}
}

