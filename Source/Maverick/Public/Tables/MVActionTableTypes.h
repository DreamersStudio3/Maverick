#pragma once

#include "CoreMinimal.h"
#include "MVActionTableTypes.generated.h"

UENUM(BlueprintType)
enum class EMVActionDomain : uint8
{
	None UMETA(DisplayName = "None"),
	Attack UMETA(DisplayName = "Attack"),
	Dead UMETA(DisplayName = "Dead"),
	HitReaction UMETA(DisplayName = "Hit Reaction"),
	Dodge UMETA(DisplayName = "Dodge"),
	Skill UMETA(DisplayName = "Skill")
};

USTRUCT(BlueprintType)
struct MAVERICK_API FMVActionRequest
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Action")
	EMVActionDomain Domain = EMVActionDomain::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Action")
	FName RowName = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Action")
	FName StartSection = NAME_None;

	bool IsValid() const
	{
		return Domain != EMVActionDomain::None && !RowName.IsNone();
	}

	void Reset()
	{
		Domain = EMVActionDomain::None;
		RowName = NAME_None;
		StartSection = NAME_None;
	}
};

UENUM(BlueprintType)
enum class EMVActionResourceCostType : uint8
{
	None,
	Instant,
	PerSecond,
	OnDemand
};

UENUM(BlueprintType)
enum class EMVActionHitReactionType : uint8
{
	// 강인도 파괴 시 재생할 피격 분류(Hitreact_Content 기준). 미파괴 피격은 분류와 무관하게 부위별 Flinch additive.
	// 기존 에셋·Chooser의 숫자 값을 지키려고 1~6은 자리를 유지하고 새 분류는 뒤에 붙인다.
	None,
	Medium, // 부위별 중간 피격. 서 있는 자세 유지
	Stagger, // 휘청이다 땅을 짚는 피격. Downed 자세로 끝난다
	Stumble, // 발을 구르며 밀려나는 피격. 서 있는 자세 유지
	KnockDown, // 넘어지는 피격. 엎드림·누움 자세로 끝난다
	Airborne, // 공중에 뜨는 피격. 기존 Start·Loop·End 섹션 몽타주 사용
	Groggy,
	Heavy, // 부위별 강한 피격. 서 있는 자세 유지
	Slamdown, // 제자리에서 바닥에 내리꽂히는 피격
	Trip // 다리가 걸려 넘어지는 피격
};

UENUM(BlueprintType)
enum class EMVHitReactionDir : uint8
{
	Front,
	Left,
	Right,
	Back
};

namespace MVActionHitReactions
{
	FORCEINLINE bool IsKnockDownOrAirborne(const EMVActionHitReactionType HitReactionType)
	{
		return HitReactionType == EMVActionHitReactionType::KnockDown
			|| HitReactionType == EMVActionHitReactionType::Airborne;
	}
}
