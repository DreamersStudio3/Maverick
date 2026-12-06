#include "Animation/NotifyStates/MVAnimNotifyState_TempoImpact.h"
#include "Combat/Weapon/MVTempoAbility.h"
#include "Components/MVCombatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Sound/SoundCue.h"
#include "Kismet/GameplayStatics.h"

namespace
{
UMVTempoAbility* FindTempoNotifyAbility(USkeletalMeshComponent* Mesh)
{
	const AActor* Owner = Mesh ? Mesh->GetOwner() : nullptr;
	const auto* Combat = Owner ? Owner->FindComponentByClass<UMVCombatComponent>() : nullptr;
	return Combat ? Cast<UMVTempoAbility>(Combat->CurrentAbilityInstance.Get()) : nullptr;
}
}

UMVAnimNotifyState_TempoImpact::UMVAnimNotifyState_TempoImpact()
{
	AbilityClass = UMVTempoAbility::StaticClass();
}

void UMVAnimNotifyState_TempoImpact::NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, float Duration, const FAnimNotifyEventReference& Event)
{
#if WITH_EDITOR
	// 몽타주 에디터 미리보기도 게임과 같은 타이밍(구간 시작)에 큐를 들려준다.
	if (Mesh && Mesh->GetWorld() && Mesh->GetWorld()->WorldType == EWorldType::EditorPreview)
	{
		if (ImpactCue) UGameplayStatics::PlaySoundAtLocation(Mesh, ImpactCue, Mesh->GetComponentLocation());
		return;
	}
#endif
	if (auto* Ability = FindTempoNotifyAbility(Mesh))
	{
		Super::NotifyBegin(Mesh, Anim, Duration, Event);
		if (Ability->GetAbilityNotifyInstanceId() == Event.GetNotifyInstanceID()) Ability->BeginImpact(Area, ImpactCue);
	}
}

void UMVAnimNotifyState_TempoImpact::NotifyTick(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, float Delta, const FAnimNotifyEventReference& Event)
{
	auto* Ability = FindTempoNotifyAbility(Mesh);
	if (Ability && Ability->GetAbilityNotifyInstanceId() == Event.GetNotifyInstanceID()) Ability->TickImpact(Area);
}

void UMVAnimNotifyState_TempoImpact::NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, const FAnimNotifyEventReference& Event)
{
	auto* Ability = FindTempoNotifyAbility(Mesh);
	if (!Ability || Ability->GetAbilityNotifyInstanceId() != Event.GetNotifyInstanceID()) return;
	Super::NotifyEnd(Mesh, Anim, Event);
}
