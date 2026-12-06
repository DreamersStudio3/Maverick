#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "UObject/Object.h"
#include "MVPlayerGamepadSkillInput.generated.h"

class AMVPlayerCharacter;
class UInputAction;
class UInputComponent;
struct FInputActionInstance;

/**
 * 게임패드에서 한 버튼이 '탭=스킬, 누른 채=조합키'를 겸하는 입력을 InputManager 제출로 변환한다.
 * LB 탭은 Q, LT 탭은 E, RT는 W, Y는 E를 제출한다. LB+RB·LB+Y·LT+RT 조합은 기존 Blueprint 분기와
 * Enhanced Input 코드 액션이 처리하며, 이 객체는 누르는 동안 다른 공격·스킬 입력이 시작된 탭 버튼의
 * 해제 제출만 막는다. IA_SkillW·IA_SkillE에 매핑된 키보드 Shift+우클릭·Shift+좌클릭도 같은 경로로 제출된다.
 * 그 밖의 키보드 입력과 BP의 Q·W·E·R 분기는 소유하지 않는다.
 * 플레이어 SetupPlayerInputComponent에서 BindInput으로 한 번 구독하고, 입력 컴포넌트 수명에 따라 해제된다.
 */
UCLASS(BlueprintType, DefaultToInstanced, EditInlineNew)
class MAVERICK_API UMVPlayerGamepadSkillInput : public UObject
{
	GENERATED_BODY()

public:
	UMVPlayerGamepadSkillInput();

	void BindInput(AMVPlayerCharacter& Owner, UInputComponent& Input);

protected:
	/** 이 시간보다 오래 누르고 떼면 탭으로 보지 않는다. */
	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill", meta = (ClampMin = "0.05", Units = "s"))
	float MaxTapSeconds = 0.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill")
	TObjectPtr<UInputAction> QTapAction;

	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill")
	TObjectPtr<UInputAction> ETapAction;

	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill")
	TObjectPtr<UInputAction> SkillWAction;

	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill")
	TObjectPtr<UInputAction> SkillEAction;

	/** 탭 버튼을 누른 동안 시작되면 해당 탭 제출을 취소하는 입력. */
	UPROPERTY(EditDefaultsOnly, Category = "Gamepad Skill")
	TArray<TObjectPtr<UInputAction>> ChordConsumerActions;

private:
	struct FTapState
	{
		bool bHeld = false;
		bool bConsumed = false;
		double PressedTime = 0.0;
	};

	void HandleQTapStarted() { BeginTap(QTap); }
	void HandleQTapCompleted() { EndTap(QTap, QTapSkillTag()); }
	void HandleETapStarted() { BeginTap(ETap); }
	void HandleETapCompleted() { EndTap(ETap, ETapSkillTag()); }
	void HandleSkillWStarted();
	void HandleSkillEStarted();
	void HandleConsumerStarted();

	void BeginTap(FTapState& State);
	void EndTap(FTapState& State, const FGameplayTag& SkillTag);
	void Submit(const FGameplayTag& SkillTag) const;
	static FGameplayTag QTapSkillTag();
	static FGameplayTag ETapSkillTag();

	TWeakObjectPtr<AMVPlayerCharacter> OwnerCharacter;
	FTapState QTap;
	FTapState ETap;
};
