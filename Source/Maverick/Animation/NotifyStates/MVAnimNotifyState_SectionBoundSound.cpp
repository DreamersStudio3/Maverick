#include "Animation/NotifyStates/MVAnimNotifyState_SectionBoundSound.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/AudioComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

namespace
{
// 한 프레임 진행량이 아주 작을 때도 섹션 끝 도달을 놓치지 않도록 쓰는 최소 허용 오차(초).
constexpr float MVSectionBoundSoundMinEndTolerance = 1.0f / 30.0f;

UAnimMontage* ResolveSectionBoundSoundMontage(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation)
{
	if (UAnimMontage* Montage = Cast<UAnimMontage>(Animation))
	{
		return Montage;
	}

	const UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	return AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
}
}

void UMVAnimNotifyState_SectionBoundSound::NotifyBegin(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const float TotalDuration,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

	if (!MeshComp || !Sound)
	{
		return;
	}

	// 같은 메시에서 이전 재생이 정리되지 않았다면 중단된 것으로 보고 먼저 내보낸다.
	if (FMVSectionBoundSoundPlayback* Previous = Playbacks.Find(MeshComp))
	{
		ResolveSectionBoundSound(*Previous, false);
	}

	FMVSectionBoundSoundPlayback Playback;
	Playback.AudioComponent = UGameplayStatics::SpawnSoundAttached(
		Sound, MeshComp, AttachName, FVector::ZeroVector, EAttachLocation::SnapToTarget,
		false, VolumeMultiplier, PitchMultiplier, SoundStartTime);

	UAnimMontage* Montage = ResolveSectionBoundSoundMontage(MeshComp, Animation);
	const UAnimInstance* AnimInstance = MeshComp->GetAnimInstance();
	if (Montage && AnimInstance)
	{
		Playback.Montage = Montage;
		Playback.LastPosition = AnimInstance->Montage_GetPosition(Montage);
		const int32 SectionIndex = Montage->GetSectionIndexFromPosition(Playback.LastPosition);
		if (SectionIndex != INDEX_NONE)
		{
			float SectionStartTime = 0.0f;
			Montage->GetSectionStartAndEndTime(SectionIndex, SectionStartTime, Playback.StartSectionEndTime);
			Playback.StartSection = Montage->GetSectionName(SectionIndex);
		}
	}

	// TODO(ChargeSoundTrace): 차지음 조기 해제 정지 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[ChargeSoundTrace] F=%llu %s Begin Anim=%s Montage=%s Section=%s Pos=%.3f SectionEnd=%.3f Audio=%d"),
		GFrameCounter, *GetNameSafe(MeshComp->GetOwner()), *GetNameSafe(Animation), *GetNameSafe(Playback.Montage.Get()),
		*Playback.StartSection.ToString(), Playback.LastPosition, Playback.StartSectionEndTime, Playback.AudioComponent.IsValid() ? 1 : 0);
	Playbacks.Add(MeshComp, Playback);
}

void UMVAnimNotifyState_SectionBoundSound::NotifyTick(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const float FrameDeltaTime,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);

	FMVSectionBoundSoundPlayback* Playback = Playbacks.Find(MeshComp);
	// TODO(ChargeSoundTrace): 차지음 조기 해제 정지 조사용 임시 로그
	{
		const UAnimInstance* TraceAnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
		UAnimMontage* TraceMontage = Playback ? Playback->Montage.Get() : nullptr;
		UE_LOG(LogTemp, Warning, TEXT("[ChargeSoundTrace] F=%llu Tick Found=%d Resolved=%d Playing=%d Section=%s Pos=%.3f Last=%.3f"),
			GFrameCounter, Playback ? 1 : 0, Playback && Playback->bResolved ? 1 : 0,
			TraceAnimInstance && TraceMontage && TraceAnimInstance->Montage_IsPlaying(TraceMontage) ? 1 : 0,
			TraceAnimInstance && TraceMontage ? *TraceAnimInstance->Montage_GetCurrentSection(TraceMontage).ToString() : TEXT("-"),
			TraceAnimInstance && TraceMontage ? TraceAnimInstance->Montage_GetPosition(TraceMontage) : -1.0f,
			Playback ? Playback->LastPosition : -1.0f);
	}
	if (!Playback || Playback->bResolved)
	{
		return;
	}

	UAnimMontage* Montage = Playback->Montage.Get();
	const UAnimInstance* AnimInstance = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
	if (!Montage || !AnimInstance || Playback->StartSection.IsNone())
	{
		return;
	}

	if (!AnimInstance->Montage_IsPlaying(Montage))
	{
		ResolveSectionBoundSound(*Playback, false);
		return;
	}

	if (AnimInstance->Montage_GetCurrentSection(Montage) != Playback->StartSection)
	{
		// 섹션을 벗어난 프레임: 직전 위치가 섹션 끝에 닿아 있었으면 자연 진행, 아니면 점프로 본다.
		ResolveSectionBoundSound(*Playback, HasReachedSectionBoundSoundEnd(*Playback));
		return;
	}

	const float Position = AnimInstance->Montage_GetPosition(Montage);
	Playback->LastAdvance = FMath::Max(0.0f, Position - Playback->LastPosition);
	Playback->LastPosition = Position;
}

void UMVAnimNotifyState_SectionBoundSound::NotifyEnd(
	USkeletalMeshComponent* MeshComp,
	UAnimSequenceBase* Animation,
	const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyEnd(MeshComp, Animation, EventReference);

	FMVSectionBoundSoundPlayback Playback;
	const bool bFound = Playbacks.RemoveAndCopyValue(MeshComp, Playback);
	// TODO(ChargeSoundTrace): 차지음 조기 해제 정지 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[ChargeSoundTrace] F=%llu End Found=%d Resolved=%d Last=%.3f SectionEnd=%.3f"),
		GFrameCounter, bFound ? 1 : 0, Playback.bResolved ? 1 : 0, Playback.LastPosition, Playback.StartSectionEndTime);
	if (!bFound)
	{
		return;
	}

	// 섹션을 판정하기 전에 상태가 끝났다면 같은 기준으로 판정하고, 섹션 정보가 없으면 소리를 그대로 둔다.
	if (!Playback.bResolved)
	{
		ResolveSectionBoundSound(Playback, Playback.StartSection.IsNone() || HasReachedSectionBoundSoundEnd(Playback));
	}
}

FString UMVAnimNotifyState_SectionBoundSound::GetNotifyName_Implementation() const
{
	return Sound ? FString::Printf(TEXT("Section Sound: %s"), *Sound->GetName()) : TEXT("Section Sound");
}

void UMVAnimNotifyState_SectionBoundSound::ResolveSectionBoundSound(
	FMVSectionBoundSoundPlayback& Playback,
	const bool bCompleted) const
{
	Playback.bResolved = true;
	UAudioComponent* AudioComponent = Playback.AudioComponent.Get();
	// TODO(ChargeSoundTrace): 차지음 조기 해제 정지 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[ChargeSoundTrace] F=%llu Resolve Completed=%d Audio=%d Playing=%d Last=%.3f Advance=%.3f SectionEnd=%.3f"),
		GFrameCounter, bCompleted ? 1 : 0, AudioComponent ? 1 : 0, AudioComponent && AudioComponent->IsPlaying() ? 1 : 0,
		Playback.LastPosition, Playback.LastAdvance, Playback.StartSectionEndTime);
	if (!bCompleted && AudioComponent && AudioComponent->IsPlaying())
	{
		AudioComponent->FadeOut(InterruptFadeOutTime, 0.0f);
	}
}

bool UMVAnimNotifyState_SectionBoundSound::HasReachedSectionBoundSoundEnd(const FMVSectionBoundSoundPlayback& Playback)
{
	const float Tolerance = FMath::Max(MVSectionBoundSoundMinEndTolerance, Playback.LastAdvance * 1.5f);
	return Playback.LastPosition + Tolerance >= Playback.StartSectionEndTime;
}
