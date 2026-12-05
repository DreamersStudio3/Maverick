#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "MVAnimNotifyState_SectionBoundSound.generated.h"

class UAnimMontage;
class UAudioComponent;
class USoundBase;

/**
 * 시작한 몽타주 섹션을 끝까지 재생하면 유지되고, 중간에 벗어나면 페이드 아웃되는 사운드.
 *
 * 차지 LeadIn처럼 섹션 점프·취소로 끊길 수 있는 구간의 사운드에 쓴다. NotifyBegin에서 소리를 메시에
 * 붙여 재생하고 시작 섹션과 그 끝 시각을 기록한다. 몽타주가 시작 섹션을 벗어나는 순간 직전 위치가 섹션
 * 끝에 닿아 있었으면 자연 진행으로 보고 소리를 끝까지 두며, 아니면(점프·정지·중단) 페이드 아웃한다.
 * 섹션 이탈을 감지할 수 있도록 상태 구간은 시작 섹션 끝을 넘겨 배치한다. 재생 상태는 메시별로 보관한다.
 */
UCLASS(meta = (DisplayName = "MV Section Bound Sound"))
class MAVERICK_API UMVAnimNotifyState_SectionBoundSound : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyTick(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		float FrameDeltaTime,
		const FAnimNotifyEventReference& EventReference) override;

	virtual void NotifyEnd(
		USkeletalMeshComponent* MeshComp,
		UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;

	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0"))
	float VolumeMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0"))
	float PitchMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
	FName AttachName;

	// 소리를 처음부터가 아니라 이 시점(초)부터 재생한다. 소리의 피크를 섹션 끝에 맞출 때 쓴다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0", Units = "s"))
	float SoundStartTime = 0.0f;

	// 시작 섹션을 끝까지 재생하지 못하고 벗어났을 때의 페이드 아웃 시간.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = "0.0", Units = "s"))
	float InterruptFadeOutTime = 0.1f;

private:
	struct FMVSectionBoundSoundPlayback
	{
		TWeakObjectPtr<UAudioComponent> AudioComponent;
		TWeakObjectPtr<UAnimMontage> Montage;
		FName StartSection;
		float StartSectionEndTime = 0.0f;
		float LastPosition = 0.0f;
		float LastAdvance = 0.0f;
		bool bResolved = false;
	};

	void ResolveSectionBoundSound(FMVSectionBoundSoundPlayback& Playback, bool bCompleted) const;
	static bool HasReachedSectionBoundSoundEnd(const FMVSectionBoundSoundPlayback& Playback);

	TMap<TWeakObjectPtr<USkeletalMeshComponent>, FMVSectionBoundSoundPlayback> Playbacks;
};
