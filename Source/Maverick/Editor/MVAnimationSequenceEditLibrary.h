#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MVAnimationSequenceEditLibrary.generated.h"

class UAnimSequence;

/**
 * 에디터 애니메이션 컨트롤러와 Python 편집 도구 사이의 연결
 * 모델의 프레임 속도 변경을 재생 샘플링 설정에 반영하며 키 작성과 패키지 저장은 호출자가 담당
 * 게임 실행 환경에서는 편집하지 않음
 */
UCLASS()
class MAVERICK_API UMVAnimationSequenceEditLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** 컨트롤러 키 작성이 끝난 모델의 프레임 속도를 재생 데이터에 동기화 */
	UFUNCTION(BlueprintCallable, Category = "Maverick|Editor|Animation", meta = (DevelopmentOnly))
	static bool FinalizeAnimationFrameRate(UAnimSequence* Sequence);
};
