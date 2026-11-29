// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Enum/CharacterLocomotionEnums.h"
#include "Struct/CharacterLocomotionStructs.h"

#include "MVAnimInstanceBase.generated.h"

class AMVCharacterBase;
class UAnimMontage;
class UAnimSequence;
class UCharacterMovementComponent;

/**
 * 캐릭터 메인 ABP의 C++ 데이터 공급자.
 *
 * AMVCharacterBase와 CharacterMovement에서 gait·속도·방향·가속·피벗 값을 매 프레임 복사해
 * 메인 ABP와 Linked Anim Layer가 Property Access로 읽게 한다. 상태 머신 전이와 포즈 합성은
 * Blueprint가 소유하고, 이 타입은 질주 반전 복귀 속도 외의 게임 상태를 변경하지 않는다.
 *
 * Cycle 방향 계약:
 *   - LocomotionDirection: 캐릭터가 계산한 8방향 구간.
 *   - CycleCardinalDirection: 히스테리시스 5°의 4방향(F/R/B/L). FR/FL은 F, BR/BL은 B로 묶고
 *     측면 경계는 67.5°/112.5°. 빈 대각 슬롯의 대체 기준.
 *   - IsPivot: 질주 중 가속과 속도가 반대일 때만 참. 걷기·달리기 방향 전환은 Cycle 관성 블렌드로 처리.
 *   - SelectLayerRunStopSequence: 가속이 끊긴 프레임의 속도·Gait·락온·방향 스냅샷으로 스탠스 RunStop 4방향 선택.
 *     걷기·고속 비락온 정지는 기존 Stop State 경로. 레이어 BlueprintThreadSafeUpdateAnimation에서 매 프레임 호출.
 *   - SelectLayerCycleSequence: 레이어 스레드 세이프 갱신에서 self 기준으로 메인 ABP를 찾아 호출.
 *     8방향 슬롯 우선, 빈 슬롯은 4방향 슬롯으로 대체하며 실제 이동 각도와의 차이는
 *     GetLayerMovingDirection을 입력받는 레이어의 Orientation Warping이 보정한다.
 *
 * 질주 반전: 몽타주 재생(PivotCheck·IsPivot 동시 충족)과 재진입 잠금(PlayOn)은 ABP_Base.Pivot_Sprint가 소유한다.
 * UpdateSprintPivotMontage는 회전 완료 후 남은 정지 구간을 끊고, 다음 애님 갱신부터 0.35초 램프로 CharacterMovement 속도를
 * 질주 최고 속도까지 올려 Cycle로 복귀시키며(같은 프레임은 몽타주 루트 모션이 속도를 덮어씀), 잠금은 몽타주 종료 시 ABP EventGraph가 PivotEnd로 해제한다.
 */
UCLASS()
class MAVERICK_API UMVAnimInstanceBase : public UAnimInstance
{
	GENERATED_BODY()
	
protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

private:
	void ReceiveCharacterData();
	void GetLocationData(float DeltaTime);
	void GetVelocityData();
	void GetRotationData(float DeltaTime);
	void GetAccelerationData(float DeltaTime);
	void GetCharacterStateData();
	void CalculatePivotState();
	void UpdateCycleCardinalDirection();
	void LatchStopEntrySnapshot();

	static const UMVAnimInstanceBase* ResolveMainAnimInstance(const UAnimInstance* LayerInstance);

public:
	/**
	 * Linked Layer에서 메인 ABP의 8방향 슬롯을 고른다. 빈 슬롯은 CycleCardinalDirection 슬롯, 그것도 비어 있으면 F 슬롯.
	 * LayerInstance는 호출한 레이어 자신(self)이며 메인 ABP가 UMVAnimInstanceBase가 아니면 F 슬롯을 반환한다.
	 */
	UFUNCTION(BlueprintPure, Category = "AnimBPData_Velocity", meta = (BlueprintThreadSafe, DefaultToSelf = "LayerInstance", HidePin = "LayerInstance"))
	static UAnimSequence* SelectLayerCycleSequence(
		const UAnimInstance* LayerInstance,
		UAnimSequence* F,
		UAnimSequence* FR,
		UAnimSequence* R,
		UAnimSequence* BR,
		UAnimSequence* B,
		UAnimSequence* BL,
		UAnimSequence* L,
		UAnimSequence* FL);

	/**
	 * 질주 반전 몽타주를 회전 완료 시점에 루트 모션을 끄고 Inertialization으로 종료한 뒤 속도를 질주 최고 속도로 맞춘다.
	 * 이동 입력 유지, MinPlayTime 경과, 액터 전방과 가속 방향의 내적이 FacingDotThreshold 이상일 때만 중단한다.
	 */
	UFUNCTION(BlueprintCallable, Category = "AnimBPData_Pivot")
	void UpdateSprintPivotMontage(UAnimMontage* PivotMontage, float BlendOutTime = 0.2f, float FacingDotThreshold = 0.9f, float MinPlayTime = 0.3f);

	/**
	 * 달리기 정지에 쓸 스탠스 RunStop 시퀀스를 고른다. 걷기, 락온이 아닌 고속 정지(SprintStop 경로)는 제외한다.
	 * 방향은 이동 각도의 최근접 4방향, 해당 슬롯이 없으면 F. 사용 불가면 bUseRunStop=false, nullptr.
	 */
	UFUNCTION(BlueprintPure, Category = "AnimBPData_Velocity", meta = (BlueprintThreadSafe, DefaultToSelf = "LayerInstance", HidePin = "LayerInstance"))
	static UAnimSequence* SelectLayerRunStopSequence(
		const UAnimInstance* LayerInstance,
		UAnimSequence* F,
		UAnimSequence* B,
		UAnimSequence* L,
		UAnimSequence* R,
		bool& bUseRunStop);

	/** Linked Layer의 Orientation Warping 입력용 메인 ABP MovingDirection. 메인 ABP가 없으면 0 */
	UFUNCTION(BlueprintPure, Category = "AnimBPData_Velocity", meta = (BlueprintThreadSafe, DefaultToSelf = "LayerInstance", HidePin = "LayerInstance"))
	static float GetLayerMovingDirection(const UAnimInstance* LayerInstance);

	// Character Data
public:
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Character")
	TObjectPtr<AMVCharacterBase> Character;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Character")
	TObjectPtr<UCharacterMovementComponent> CharcterMovementComponent;

	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Character")
	EGait IncomingGait;
	UPROPERTY(BlueprintReadWrite, Category = "AnimBPData_Character")
	FCharacterInputState CharacterInputState;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Character")
	uint8 bIsFalling : 1;

	// Location Data
public:
	FVector PreviousWorldLocation;
	FVector CurrentWorldLocation;

	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Location")
	float LocationDelta;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Location")
	float DisplacementSpeed;

	// Velocity Data
public:
	FVector PreviousVelocity;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	FVector Velocity;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	float FallSpeed;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	uint8 bHasVelocity2D : 1;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	float GroundSpeed;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	float MovingDirection;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	float MovingDirectionFromAcceleration;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	ELocomotionDirection LocomotionDirection;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	ELocomotionDirection LocomotionDirectionFromAcceleration;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Velocity")
	ELocomotionDirection CycleCardinalDirection = ELocomotionDirection::F;

	// Rotation Data
public:
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Rotation")
	FRotator ActorRotation;
	float PreActorYaw;
	float ActorYaw;
	float ActorYawDelta;
	
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Rotation")
	float LeanAngle;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Rotation")
	float CharacterLookDirectionPitch;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Rotation")
	float CharacterLookDirectionYaw;

	// Acceleration Data
public:
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Acceleration")
	FVector CurrentAcceleration;

	FVector PreviousAcceleration2D;
	FVector CurrentAcceleration2D;

	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Acceleration")
	uint8 IsAccelerating : 1;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Acceleration")
	FVector RelativeAcceleration;

	// Character State Data
public:
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_CharacterState")
	EGait CurrentGait;
	EGait PreviousGait;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_CharacterState")
	uint8 bGaitChanged : 1;
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_CharacterState")
	uint8 bActionRunning : 1;

	// Pivot Data
public:
	UPROPERTY(BlueprintReadOnly, Category = "AnimBPData_Pivot")
	uint8 IsPivot : 1;

	// 질주 반전 복귀 속도: 루트 모션 몽타주 갱신은 같은 프레임 이동 계산 전에 실행되므로 다음 갱신부터 램프 적용
private:
	void ApplyPendingSprintPivotVelocity(float DeltaSeconds);
	bool bPendingSprintPivotVelocity = false;
	FVector PendingSprintPivotDirection = FVector::ZeroVector;
	float SprintPivotRampDuration = 0.0f;
	float SprintPivotRampElapsed = -1.0f;
	float SprintPivotRampStartSpeed = 0.0f;

	// Stop Entry Snapshot: 가속이 끊긴 프레임의 값. SelectLayerRunStopSequence가 정지 중 고정된 선택에 사용
private:
	bool bWasAccelerating = false;
	float StopEntryGroundSpeed = 0.0f;
	float StopEntryMovingDirection = 0.0f;
	EGait StopEntryGait = EGait::Walking;
	bool bStopEntryStrafing = false;

};
