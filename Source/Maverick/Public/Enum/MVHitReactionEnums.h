#pragma once

#include "CoreMinimal.h"
#include "MVHitReactionEnums.generated.h"

UENUM(BlueprintType)
enum class EMVLyingFaceDirection : uint8
{
	Front UMETA(DisplayName = "Front"),
	Back UMETA(DisplayName = "Back"),
	Left UMETA(DisplayName = "Left"),
	Right UMETA(DisplayName = "Right")
};

// 피격 부위. Hitreact_Content ENUM_BodyParts와 같은 7분류. Chooser가 부위별 피격 몽타주를 고를 때 사용
UENUM(BlueprintType)
enum class EMVHitBodyPart : uint8
{
	Head,
	Chest,
	Gut,
	ArmL,
	ArmR,
	LegL,
	LegR
};

// 피격 자세. Hitreact_Content LocoState 기준. Standing 외에는 누운 상태로 보고 기상 입력을 기다린다
UENUM(BlueprintType)
enum class EMVHitPosture : uint8
{
	Standing,
	Downed, // 무릎·손을 짚고 주저앉은 자세
	Prone, // 엎드린 자세
	Supine // 등을 대고 누운 자세
};
