// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Enum/MVSkillSlot.h"
#include "Struct/MVHashDataTableRowHandle.h" 

#include "MVSKillTree.generated.h"

/**
 * Struct to represent the state of a skill tree for a character. Unlocked Skill, Equipped Skill.
 * 무기 종류(Weapon.Type) 하나의 해금·장착 스킬 진행. WeaponComponent가 종류별로 하나씩 보관한다.
 */

USTRUCT(BlueprintType)
struct FMVSkillTreeState
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag WeaponType;

	UPROPERTY()
	TSet<FMVHashDataTableRowHandle> UnlockedSkills;

	UPROPERTY()
	TMap<EMVSkillSlot, FDataTableRowHandle> EquippedSkill;
	
};