#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Tables/MVActionRowTableTypes.h"
#include "Enum/MVHitReactionEnums.h"
#include "MVHitReactionActionTableTypes.generated.h"

/**
 * HitReaction 전용 상황별 액션 row.
 *
 * 피격 리액션은 자원 소모 정책을 갖지 않고, 공용 액션 실행 필드에 Launch 사용 여부와 종료 자세를 더한다.
 * 실제 Launch 세기는 공격 Ability가 FMVResolvedHitData로 전달한 값을 사용한다.
 * ResultPosture가 Standing이 아니면 HitReaction이 Intro·Fall·Land 시퀀스로 눕힌 뒤 기상 입력을 기다린다.
 */
USTRUCT(BlueprintType)
struct MAVERICK_API FMVHitReactionActionRow : public FMVActionRow
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Table|HitReaction|Launch")
	bool bUseLaunch = false;

	// 몽타주가 끝났을 때의 자세. Standing이 아니면 누운 상태로 전환하고 기상 row로 일어난다
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Maverick|Table|HitReaction|Posture")
	EMVHitPosture ResultPosture = EMVHitPosture::Standing;
};

USTRUCT(BlueprintType)
struct MAVERICK_API FMVHitReactionActionRowHandle
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Table|HitReaction")
	FDataTableRowHandle ActionRow;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Table|HitReaction")
	FName StartSection = NAME_None;

	bool IsValid() const
	{
		return ActionRow.DataTable && !ActionRow.RowName.IsNone();
	}

	void Reset()
	{
		ActionRow.DataTable = nullptr;
		ActionRow.RowName = NAME_None;
		StartSection = NAME_None;
	}
};
