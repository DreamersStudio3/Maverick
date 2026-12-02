#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MVPlayerSprintCamera.generated.h"

class AMVPlayerCharacter;
class ULockOnTargetComponent;
class USpringArmComponent;
class UWorld;

/**
 * PlayerCharacter 전용 질주 카메라 랙 서브모듈.
 *
 * 질주 중 SpringArm 위치 랙을 강화해 캐릭터가 화면 중앙에 고정되지 않고 진행 방향 앞쪽으로 밀려나게 한다.
 * BP SpringArm의 랙 설정을 기본값으로 캐시하고, 질주 가중치에 따라 질주 랙 설정과 보간한다.
 *
 * 책임:
 *   - 질주(Gait Sprinting + 이동 입력) 여부로 질주 가중치를 BlendIn/BlendOut 속도로 보간한다.
 *   - 가중치에 따라 CameraLagSpeed·CameraLagMaxDistance를 기본값과 질주값 사이에서 적용한다.
 *   - 락온 중에는 bApplyWhileLockedOn이 아니면 기본값으로 복귀해 락온 프레이밍을 유지한다.
 *   - 위치 랙만 다루며 회전 랙과 ControlRotation은 건드리지 않는다.
 *
 * 라이프사이클:
 *   1) PlayerCharacter BeginPlay -> Initialize로 SpringArm·LockOnTarget을 찾고 기본 랙 값을 캐시한다.
 *   2) PlayerCharacter Tick -> Tick에서 질주 가중치를 갱신하고 SpringArm에 적용한다.
 *   3) PlayerCharacter EndPlay -> Deinitialize로 캐시한 기본 랙 값을 복원한다.
 */
UCLASS(BlueprintType, DefaultToInstanced, EditInlineNew)
class MAVERICK_API UMVPlayerSprintCamera : public UObject
{
	GENERATED_BODY()

public:
	virtual UWorld* GetWorld() const override;

	void Initialize(AMVPlayerCharacter& InOwnerCharacter);
	void Deinitialize();
	void Tick(float DeltaTime);

	UFUNCTION(BlueprintPure, Category = "Maverick|Camera|Sprint")
	float GetSprintLagAlpha() const { return SprintLagAlpha; }

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint")
	bool bEnableSprintCameraLag = true;

	/** 질주 중 CameraLagSpeed. 낮을수록 카메라가 늦게 따라와 캐릭터가 앞서 나간다 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint", meta = (ClampMin = "0.1"))
	float SprintCameraLagSpeed = 3.0f;

	/** 질주 중 CameraLagMaxDistance. 0이면 SpringArm 기본값 유지 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint", meta = (ClampMin = "0.0"))
	float SprintCameraLagMaxDistance = 220.0f;

	/** 질주 진입 시 초당 가중치 증가량 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint", meta = (ClampMin = "0.01"))
	float SprintLagBlendInSpeed = 3.0f;

	/** 질주 해제 시 초당 가중치 감소량 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint", meta = (ClampMin = "0.01"))
	float SprintLagBlendOutSpeed = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Camera|Sprint")
	bool bApplyWhileLockedOn = false;

private:
	bool ShouldApplySprintLag() const;
	void ApplySprintLag();

	TWeakObjectPtr<AMVPlayerCharacter> OwnerCharacter;
	TWeakObjectPtr<USpringArmComponent> SpringArm;
	TWeakObjectPtr<ULockOnTargetComponent> LockOnTargetComponent;
	bool bBaseEnableCameraLag = false;
	float BaseCameraLagSpeed = 10.0f;
	float BaseCameraLagMaxDistance = 0.0f;
	float SprintLagAlpha = 0.0f;
};
