#pragma once
#include "Commandlets/Commandlet.h"
#include "MVMannequinBossCommandlet.generated.h"

/** 새 마네퀸 보스 전용 에셋을 구성하고 스켈레톤과 StateTree 연결을 검증한다. */
UCLASS()
class UMVMannequinBossCommandlet : public UCommandlet
{
	GENERATED_BODY()
public:
	virtual int32 Main(const FString& Params) override;
};
