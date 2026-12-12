// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Public/Tables/MVActionTableTypes.h"
#include "Public/Struct/MVHitTypes.h"
#include "Public/Enum/MVHitReactionEnums.h"
#include "Engine/DataTable.h"
#include "Interface/MVActionInputHandlerInterface.h"

#include "MVHitReaction.generated.h"



USTRUCT(BlueprintType)
struct FMHitReactionChooserInput
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMVActionHitReactionType HitReactionType = EMVActionHitReactionType::None;

	// 공격자가 있는 쪽. 피격자 정면 기준 -45~45도 Front, 45~135도 Right, 135~225도 Back, 225~315도 Left
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMVHitReactionDir HitReactionDir = EMVHitReactionDir::Front;

	// 맞은 부위. 맞은 위치에서 가장 가까운 물리 바디 본으로 판정하고, 판정할 수 없으면 Chest
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMVHitBodyPart HitBodyPart = EMVHitBodyPart::Chest;

	// 맞은 순간의 자세. 누운 상태면 누운 자세, 아니면 Standing
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	EMVHitPosture CurrentPosture = EMVHitPosture::Standing;

	// PoiseBreak가 아닐 시 Additive만
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bPoiseBreak = false;
	
	// 공중에서 맞을 시 Additive만
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsAir = false;

	// 그로기 상태에서 맞을 시 Additive만
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bIsGroggy = false;
};


class UChooserTable;
class UMVStatComponent;
class UMVActionComponent;
class UMVInputManagerComponent;

/**
 * Chooser 기반 피격 표현과 Groggy·누움(Intro·Fall·Land) 시퀀스를 담당한다.
 * 피격 방향(공격자 위치 4구역)·맞은 부위·현재 자세를 Chooser 입력으로 만들고, 강인도 파괴 시 공격자 방향으로 몸을 보정한다.
 * 누울지는 피격 타입이 아니라 선택된 row의 ResultPosture가 정한다. 누우면 마지막 섹션을 반복하고, 입력(CanGetupDelay 이후)이나 AutoGetupDelay로 기상한다.
 * 넘어지는 중 들어온 행동 입력 버퍼는 누운 순간 다시 보내 탈출 회피로 이어지게 한다.
 * Stat이 Groggy의 진입·해제를 결정하고, 이 컴포넌트는 자신이 시작한 액션의 실행 ID를 관리한다.
 * 자연 회복은 소유 액션을 End로 전환하고, Action의 교체 결과에 따라 소유 기록을 정리하거나 Groggy를 복구한다.
 * BeginPlay에서 입력·사망 이벤트를 연결하고, EndPlay에서 입력·이벤트·타이머를 해제한다.
 * Blueprint는 피격·기상 Row와 몽타주 섹션을 구성한다.
 */
UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class MAVERICK_API UMVHitReaction : public UActorComponent, public IMVActionInputHandlerInterface
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UMVHitReaction();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// Hit Event Binding
	UFUNCTION(BlueprintCallable)
	void HandleHitEvent(const FMVResolvedHitData& HitData);

	bool IsManagingGroggyAction(int32 ActionInstanceId) const;

	// Input Action Handler
	virtual bool TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput) override;

private:
	// HitDirection: 피격자 위치 - 공격자 위치(월드). 공격자가 있는 쪽을 4구역으로 판정한다
	EMVHitReactionDir CalculateHitDirection(const FVector& HitDirection) const;
	EMVHitBodyPart ResolveHitBodyPart(const FVector& HitLocation, FName& OutBoneName) const;
	EMVHitPosture ResolveRowResultPosture(const FDataTableRowHandle& RowHandle) const;
	bool PlayHitReaction(const FDataTableRowHandle& HitReactionRowHandle, bool AdditiveCondition);
	// 판정된 구역의 정중앙에 공격자가 오도록 Yaw를 보정한다. 예: Front면 공격자를 정면으로 바라본다
	void AdjustActionRotation(const FMHitReactionChooserInput& ChooserInput, const FVector& HitDirection, bool AdditiveCondition);
	// 재생 중인 몽타주에서 SectionName 시작까지 남은 시간. 섹션이 없거나 지났으면 0
	float GetTimeUntilActiveSection(FName SectionName) const;
	bool ApplyHitReactionLaunch(const FVector& HitDirection, const FMVHitLaunchData& HitLaunchData);
	
	// Airborne, KnockDown의 HitReaction을 위함
	bool BeginHitSequence(const FMVResolvedHitData& HitData);
	// Groggy의 HitReaction을 위함
	bool BeginGroggySequence(const FDataTableRowHandle& RowHandle);
	bool StartGroggyAction(const FDataTableRowHandle& RowHandle, FName StartSection = NAME_None);
	void ClearHitSequence();
	void ClearGroggySequence();

	// Owner의 MovementMode가 바뀌었을 때의 이벤트에 호출되는 호출되는 함수 -> HitSequenceTimerHandle를 Clear하고, HitSequenceLandSectionName을 Play한다.
	UFUNCTION()
	void OwnerCharacterLandEvent(ACharacter* Character, EMovementMode PrevMovementMode, uint8 PreviousCustomMode);
	void EndHitSequence();
	// 누운 루프가 몽타주 끝에서 멈추지 않도록 마지막 섹션을 자기 자신으로 잇는다
	void LoopLyingSection();
	void GetUpCharacter();
	UFUNCTION()
	void UnbindCharacterMovementEvent(bool bNewState);
	// Groggy에서 회복되는 애니메이션 실행
	UFUNCTION()
	void EndGroggySequence();
	UFUNCTION()
	void HandleGroggyActionEnded(FName ActionTableName, FName ActionRowName, bool bInterrupted);
	void HandleGroggyActionReplacementFinished(int32 PreviousActionId, FName PreviousSection, bool bStarted);
	UFUNCTION()
	void CancelGroggyAction();
public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UChooserTable> HitReactionChooser;

	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<AMVCharacterBase> OwnerCharacter;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	int32 CanGetupDelay = 1.0f;

	// 누운 뒤 입력이 없을 때 스스로 일어나기까지의 시간(초). 0 이하면 자동 기상 없음
	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (Units = "s"))
	float AutoGetupDelay = 2.0f;

	// 물리 바디 본 이름 -> 피격 부위. 기본값은 Manny(PA_Mannequin) 기준, 다른 스켈레톤은 BP에서 교체
	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TMap<FName, EMVHitBodyPart> BoneBodyParts;

protected:
	UPROPERTY()
	TObjectPtr<UMVStatComponent> StatComponent;
	UPROPERTY()
	TObjectPtr<UMVActionComponent> ActionComponent;
	UPROPERTY()
	TObjectPtr<UMVInputManagerComponent> InputManagerComponent;

private:
	FTimerHandle HitSequenceTimerHandle;
	FTimerHandle GetUpTimerHandle;
	FTimerHandle AutoGetUpTimerHandle;
	bool bCanGetUp = false;
	// 누운 상태일 때의 자세. 누운 상태가 아니면 의미 없음
	EMVHitPosture LyingPosture = EMVHitPosture::Standing;
	int32 GroggyActionInstanceId = INDEX_NONE;
	bool bHitSequenceMovementRestricted = false;
	UPROPERTY(Transient)
	FDataTableRowHandle GroggyRowHandle;
	UPROPERTY(Transient)
	FDataTableRowHandle SelectedGetupRowHandle;

	// Initial Value

	// 누움 시퀀스 SectionName. 지상에서는 Land 섹션 시작, 공중에서는 착지 시 Land로 넘어간다
	FName HitSequenceFallSectionName = TEXT("Fall");
	FName HitSequenceLandSectionName = TEXT("Land");
	// Groggy의 Loop, End 시퀀스 재생을 위한 SectionName
	FName GroggySequenceEndSectionName = TEXT("End");

};
