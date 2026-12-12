#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"

#include "MVCombatActionTableInput.generated.h"

// 전투 행동 Chooser 입력. ActionType 태그로 행을 고른다


USTRUCT(BlueprintType)
struct FMVCombatActionTableInput
{
	GENERATED_BODY()

	void SetActionType(const FGameplayTag NewActionType)
	{
		ActionType = NewActionType;
		ActionTypeTags.Reset();
		if (ActionType.IsValid())
		{
			ActionTypeTags.AddTag(ActionType);
		}
	}

	void RefreshActionTypeTags()
	{
		if (!ActionType.IsValid())
		{
			return;
		}

		ActionTypeTags.Reset();
		ActionTypeTags.AddTag(ActionType);
	}

	UPROPERTY(BlueprintReadWrite, meta = (Categories = "Action.Combat"))
	FGameplayTag ActionType;

	UPROPERTY(BlueprintReadWrite, meta = (Categories = "Action.Combat"))
	FGameplayTagContainer ActionTypeTags;

};
