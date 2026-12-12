#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameplayTagContainer.h"
#include "MVPlayerAnimLayerInstance.generated.h"

class UMVLocomotionStanceData;
class UMVWeaponComponent;
class UMVWeaponStanceData;

/**
 * 플레이어 무기 애님 레이어(ABP_PlayerAnimLayerBase 계열)의 C++ 부모.
 *
 * 초기화 시 소유 캐릭터의 UMVWeaponComponent 현재 스탠스를 읽고 스탠스 변경 이벤트를 구독한다.
 * 스탠스가 적용될 때마다 ApplyLocomotionStance를 호출하고, 시퀀스 변수 복사는 Blueprint가 소유한다.
 * 레이어 해제 시 구독을 끊는다.
 */
UCLASS()
class MAVERICK_API UMVPlayerAnimLayerInstance : public UAnimInstance
{
	GENERATED_BODY()

protected:
	virtual void NativeInitializeAnimation() override;
	virtual void NativeUninitializeAnimation() override;

	/** 현재 로코모션 스탠스의 시퀀스를 레이어 변수로 복사한다. 스탠스가 없으면 호출하지 않는다 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Maverick|Stance")
	void ApplyLocomotionStance(UMVLocomotionStanceData* Stance);

private:
	UFUNCTION()
	void HandleActiveStanceChanged(FGameplayTag StanceTag, UMVWeaponStanceData* Stance);

	void ApplyWeaponStance(const UMVWeaponStanceData* Stance);

	TWeakObjectPtr<UMVWeaponComponent> BoundWeaponComponent;
};
