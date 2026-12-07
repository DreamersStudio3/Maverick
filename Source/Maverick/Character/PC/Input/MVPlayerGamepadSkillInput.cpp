#include "Character/PC/Input/MVPlayerGamepadSkillInput.h"

#include "Character/PC/MVPlayerCharacter.h"
#include "Components/MVInputManagerComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "InputAction.h"
#include "Tags/MVGameplayTags.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
UInputAction* MVGamepadSkillFindAction(const TCHAR* Path)
{
	ConstructorHelpers::FObjectFinder<UInputAction> Finder(Path);
	return Finder.Succeeded() ? Finder.Object : nullptr;
}
}

UMVPlayerGamepadSkillInput::UMVPlayerGamepadSkillInput()
{
	QTapAction = MVGamepadSkillFindAction(TEXT("/Game/Input/Actions/IA_GamepadSkillQTap.IA_GamepadSkillQTap"));
	ETapAction = MVGamepadSkillFindAction(TEXT("/Game/Input/Actions/IA_GamepadSkillETap.IA_GamepadSkillETap"));
	SkillWAction = MVGamepadSkillFindAction(TEXT("/Game/Input/Actions/IA_SkillW.IA_SkillW"));
	SkillEAction = MVGamepadSkillFindAction(TEXT("/Game/Input/Actions/IA_SkillE.IA_SkillE"));
	for (const TCHAR* Path : {
		TEXT("/Game/Input/Actions/IA_LightAttack.IA_LightAttack"),
		TEXT("/Game/Input/Actions/IA_SkillQ.IA_SkillQ"),
		TEXT("/Game/Input/Actions/IA_SkillR.IA_SkillR"),
		TEXT("/Game/Input/Actions/IA_SkillW.IA_SkillW"),
		TEXT("/Game/Input/Actions/IA_SkillE.IA_SkillE")})
	{
		if (UInputAction* Action = MVGamepadSkillFindAction(Path))
		{
			ChordConsumerActions.Add(Action);
		}
	}
}

void UMVPlayerGamepadSkillInput::BindInput(AMVPlayerCharacter& Owner, UInputComponent& Input)
{
	UEnhancedInputComponent* Enhanced = Cast<UEnhancedInputComponent>(&Input);
	if (!Enhanced)
	{
		return;
	}

	OwnerCharacter = &Owner;
	QTap = FTapState();
	ETap = FTapState();
	if (QTapAction)
	{
		Enhanced->BindAction(QTapAction, ETriggerEvent::Started, this, &ThisClass::HandleQTapStarted);
		Enhanced->BindAction(QTapAction, ETriggerEvent::Completed, this, &ThisClass::HandleQTapCompleted);
	}
	if (ETapAction)
	{
		Enhanced->BindAction(ETapAction, ETriggerEvent::Started, this, &ThisClass::HandleETapStarted);
		Enhanced->BindAction(ETapAction, ETriggerEvent::Completed, this, &ThisClass::HandleETapCompleted);
	}
	if (SkillWAction)
	{
		Enhanced->BindAction(SkillWAction, ETriggerEvent::Started, this, &ThisClass::HandleSkillWStarted);
	}
	if (SkillEAction)
	{
		Enhanced->BindAction(SkillEAction, ETriggerEvent::Started, this, &ThisClass::HandleSkillEStarted);
	}
	for (const UInputAction* Action : ChordConsumerActions)
	{
		if (Action)
		{
			Enhanced->BindAction(Action, ETriggerEvent::Started, this, &ThisClass::HandleConsumerStarted);
		}
	}
}

void UMVPlayerGamepadSkillInput::HandleSkillWStarted()
{
	Submit(MVGameplayTags::Action_Input_Skill_W);
}

void UMVPlayerGamepadSkillInput::HandleSkillEStarted()
{
	Submit(MVGameplayTags::Action_Input_Skill_E);
}

void UMVPlayerGamepadSkillInput::HandleConsumerStarted()
{
	// 탭 버튼을 누른 채 다른 공격·스킬이 시작되면 그 버튼은 조합키로 쓰인 것이다.
	for (FTapState* State : {&QTap, &ETap})
	{
		if (State->bHeld)
		{
			State->bConsumed = true;
		}
	}
}

void UMVPlayerGamepadSkillInput::BeginTap(FTapState& State)
{
	const UWorld* World = GetWorld();
	State.bHeld = true;
	State.bConsumed = false;
	State.PressedTime = World ? World->GetRealTimeSeconds() : 0.0;
}

void UMVPlayerGamepadSkillInput::EndTap(FTapState& State, const FGameplayTag& SkillTag)
{
	const UWorld* World = GetWorld();
	const bool bWasTap = State.bHeld && !State.bConsumed && World
		&& World->GetRealTimeSeconds() - State.PressedTime <= MaxTapSeconds;
	State = FTapState();
	if (bWasTap)
	{
		Submit(SkillTag);
	}
}

void UMVPlayerGamepadSkillInput::Submit(const FGameplayTag& SkillTag) const
{
	const AMVPlayerCharacter* Owner = OwnerCharacter.Get();
	if (UMVInputManagerComponent* InputManager = IsValid(Owner) ? Owner->InputManagerComponent.Get() : nullptr)
	{
		InputManager->SubmitActionInput(SkillTag);
	}
}

FGameplayTag UMVPlayerGamepadSkillInput::QTapSkillTag()
{
	return MVGameplayTags::Action_Input_Skill_Q;
}

FGameplayTag UMVPlayerGamepadSkillInput::ETapSkillTag()
{
	return MVGameplayTags::Action_Input_Skill_E;
}
