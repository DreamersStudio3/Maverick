#pragma once

#include "CoreMinimal.h"
#include "UI/Base/MVWidgetBase.h"
#include "MVWorldWidgetBase.generated.h"

UCLASS(Abstract, Blueprintable)
class MAVERICK_API UMVWorldWidgetBase : public UMVWidgetBase
{
	GENERATED_BODY()

public:
	static FVector GetOverheadAnchor(const AActor& Target);
};
