// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Public/Struct/MVStatusEffectTypes.h"
#include "Public/Enum/MVChainAdvancePolicy.h"
#include "Public/Enum/MVSkillImplementationState.h"
#include "Public/Tables/MVActionRowTableTypes.h"
#include "Public/Tables/MVActionTableTypes.h"

#include "MVSkillDataTableColumn.generated.h"

class UMVAbilityBase;
class UTexture2D;

/** 스윙 연결 판정에 쓰는 몸 기준 검 위치. Any는 어느 쪽과도 이어질 수 있음을 뜻한다. */
UENUM(BlueprintType)
enum class EMVAttackSwingSide : uint8
{
	Any UMETA(DisplayName = "Any"),
	Left UMETA(DisplayName = "Left"),
	Right UMETA(DisplayName = "Right")
};

USTRUCT(BlueprintType)
struct FMVSkillDataTableColumn : public FMVActionRow
{
	GENERATED_BODY()

public:
	/** 그림 완성 여부와 분리된 실행 준비 상태. 기존 행은 Ready 유지. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill")
	EMVSkillImplementationState ImplementationState = EMVSkillImplementationState::Ready;

	FMVSkillDataTableColumn()
		: DamageMultiplier(1.0f)
		, GroggyDamageMultiplier(1.0f)
		, CooldownDuration(0.0f)
		, bIsChained(false)
		, NextChainName(NAME_None)
		, InterStageCooldown(0.0f)
		, InputWindowDuration(0.0f)
	{

	}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	TSoftObjectPtr<UTexture2D> Icon;

	/** 상세 영역에만 사용하는 그림. 비어 있으면 목록 아이콘을 사용한다. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
	TSoftObjectPtr<UTexture2D> PreviewImage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common")
	TSubclassOf<UMVAbilityBase> AbilityReference;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common", meta = (ClampMin = "0.0"))
	float DamageMultiplier;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Speed")
	bool bUseAttackSpeed = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common", meta = (ClampMin = "0.0"))
	float HpCost = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common")
	float StaminaCost = 0.0f;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common")
	float MpCost = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Resource", meta = (ClampMin = "0.0"))
	float MpRecoveryPerHit = 2.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Common", meta = (ClampMin = "0.0"))
	float GroggyDamageMultiplier;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Gauge", meta = (ClampMin = "0.0"))
	float RSkillGaugeGainMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Status Effect")
	TArray<FMVStatusEffectApplication> OnHitStatusEffects;

	// 카메라 셰이크·히트스탑 프로파일 태그. 비우면 Ability 기본값, 그것도 비면 피격 반응 기반 폴백.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Feedback", meta = (Categories = "Feedback"))
	FGameplayTag FeedbackTag;

	// 스윙이 시작될 때 검 위치. 직전 공격의 SwingEndSide와 같을 때 자연스럽게 이어진다.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Basic")
	EMVAttackSwingSide SwingStartSide = EMVAttackSwingSide::Any;

	// 스윙이 끝났을 때 검 위치. 정면 내려찍기처럼 좌우가 없으면 Any.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Basic")
	EMVAttackSwingSide SwingEndSide = EMVAttackSwingSide::Any;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Skill")
	float CooldownDuration;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Chain")
	uint32 bIsChained : 1;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Chain")
	FName NextChainName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Poise")
	float PoiseAmountMultiplier = 0.0f;

	// 적 공격의 피격 분류. 강인도 파괴 시 이 분류의 몸 반응, 미파괴 시 Flinch additive.
	// 행 값을 읽는 적 Ability(박스 판정·Duelist 사슬·튜토리얼 보스)만 사용. 판정별로 분류가 다른 Ability(플레이어 무기 스킬·전기뱀장어)는 무시
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Hit")
	EMVActionHitReactionType HitReactionType = EMVActionHitReactionType::None;

	// 적 공격이 주는 강인도 피해. 무기 공격은 무기 강인도 × PoiseAmountMultiplier를 쓰고 이 값은 읽지 않는다
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attack|Hit", meta = (ClampMin = "0.0"))
	float PoiseDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill|Chain|Skill")
	float InterStageCooldown;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill|Chain|Skill")
	float InputWindowDuration;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Skill|Chain|Skill")
	EMVChainAdvancePolicy ChainAdvancePolicy = EMVChainAdvancePolicy::Immediate;

};
