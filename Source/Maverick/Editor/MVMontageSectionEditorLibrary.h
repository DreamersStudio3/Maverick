#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MVMontageSectionEditorLibrary.generated.h"

class UAnimMontage;

/**
 * 에디터 Python에서 몽타주 섹션(이름·시작 시간·다음 섹션)과 NotifyState 구간을 읽고 고치는 도구.
 * 엔진 Python은 CompositeSections를 노출하지 않고 노티파이 구간 변경 시 노티파이 설정을 다시 만들어야 해서, 시간만 바꿀 때 쓴다.
 * 에디터 빌드에서만 동작하고, 수정한 몽타주는 dirty 표시만 하며 저장은 호출자가 한다.
 */
UCLASS()
class MAVERICK_API UMVMontageSectionEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// "이름@시작초->다음섹션" 목록
	UFUNCTION(BlueprintCallable, Category = "Maverick|Editor|Montage")
	static TArray<FString> DescribeMontageSections(const UAnimMontage* Montage);

	// 섹션이 없으면 추가하고 시작 시간·다음 섹션을 지정한다. 섹션 순서는 시작 시간으로 다시 정렬
	UFUNCTION(BlueprintCallable, Category = "Maverick|Editor|Montage")
	static bool SetMontageSection(UAnimMontage* Montage, FName SectionName, float StartTime, FName NextSectionName);

	// "인덱스:클래스@시작초+길이" 목록. 인덱스는 SetMontageNotifyStateRange에 쓴다
	UFUNCTION(BlueprintCallable, Category = "Maverick|Editor|Montage")
	static TArray<FString> DescribeMontageNotifyStates(const UAnimMontage* Montage);

	// NotifyState 인스턴스(설정값)는 그대로 두고 시작·길이만 바꾼다
	UFUNCTION(BlueprintCallable, Category = "Maverick|Editor|Montage")
	static bool SetMontageNotifyStateRange(UAnimMontage* Montage, int32 NotifyIndex, float StartTime, float Duration);
};
