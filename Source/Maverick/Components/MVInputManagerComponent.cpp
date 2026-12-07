#include "Components/MVInputManagerComponent.h"

#include "Character/MVCharacterBase.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "Engine/World.h"
#include "Interface/MVActionInputHandlerInterface.h"

UMVInputManagerComponent::UMVInputManagerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UMVInputManagerComponent::BeginPlay()
{
	Super::BeginPlay();

	CacheOwnerReferences();
	if (OwnerCharacter)
	{
		OwnerCharacter->OnMovementInputReceived.AddUObject(
			this,
			&UMVInputManagerComponent::HandleOwnerMovementInput);
	}
}

bool UMVInputManagerComponent::SubmitActionInput(const FGameplayTag ActionInputTag)
{
	if (IsGameplayInputBlocked()) return false;
	if (!ActionInputTag.IsValid())
	{
		return false;
	}

	if (const AMVCharacterBase* Character = OwnerCharacter.Get())
	{
		if (Character->StatComponent && Character->StatComponent->IsDead())
		{
			ClearBufferedActionInput();
			return false;
		}
	}

	FVector2D ControllerSpaceInput = FVector2D::ZeroVector;
	bool bHasMovementInput = false;
	BuildActionInputSnapshot(ControllerSpaceInput, bHasMovementInput);

	BufferInstantActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput);
	const bool bHandled = TryRouteActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput);
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s SubmitInstant Tag=%s Handled=%d WindowOpen=%d Move=%d"),
		GFrameCounter, *GetNameSafe(GetOwner()), *ActionInputTag.ToString(), bHandled ? 1 : 0,
		IsRecoveryEscapeWindowOpen() ? 1 : 0, bHasMovementInput ? 1 : 0);
	if (bHandled)
	{
		ClearBufferedActionInput();
	}
	OnActionInputSubmitted.Broadcast(ActionInputTag, ControllerSpaceInput, bHasMovementInput);
	return true;
}

bool UMVInputManagerComponent::SubmitHoldActionInput(
	const FGameplayTag ActionInputTag,
	const EMVActionInputPhase Phase,
	const float HeldSeconds)
{
	// 차단·사망으로 조기 반환해도 해제를 놓치지 않도록 누름 상태를 먼저 갱신한다.
	if (Phase == EMVActionInputPhase::Started)
	{
		HeldActionInputTag = ActionInputTag;
	}
	else if ((Phase == EMVActionInputPhase::Completed || Phase == EMVActionInputPhase::Canceled)
		&& HeldActionInputTag.MatchesTagExact(ActionInputTag))
	{
		HeldActionInputTag = FGameplayTag();
	}

	if (IsGameplayInputBlocked()) return false;
	if (!ActionInputTag.IsValid())
	{
		return false;
	}

	if (const AMVCharacterBase* Character = OwnerCharacter.Get())
	{
		if (Character->StatComponent && Character->StatComponent->IsDead())
		{
			return false;
		}
	}

	FVector2D ControllerSpaceInput = FVector2D::ZeroVector;
	bool bHasMovementInput = false;
	BuildActionInputSnapshot(ControllerSpaceInput, bHasMovementInput);

	const bool bHandled = TryRouteHoldActionInput(
		ActionInputTag,
		Phase,
		FMath::Max(0.0f, HeldSeconds),
		ControllerSpaceInput,
		bHasMovementInput);
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s SubmitHold Tag=%s Phase=%d Held=%.3f Handled=%d WindowOpen=%d Move=%d"),
		GFrameCounter, *GetNameSafe(GetOwner()), *ActionInputTag.ToString(), static_cast<int32>(Phase), HeldSeconds,
		bHandled ? 1 : 0, IsRecoveryEscapeWindowOpen() ? 1 : 0, bHasMovementInput ? 1 : 0);
	if (bHandled)
	{
		if (BufferedActionInput.Kind == EMVBufferedActionInputKind::Hold
			&& BufferedActionInput.ActionInputTag.MatchesTagExact(ActionInputTag))
		{
			ClearBufferedActionInput();
		}
	}
	else if (Phase == EMVActionInputPhase::Started
		|| (BufferedActionInput.Kind == EMVBufferedActionInputKind::Hold
			&& BufferedActionInput.ActionInputTag.MatchesTagExact(ActionInputTag)))
	{
		BufferHoldActionInput(
			ActionInputTag,
			Phase,
			FMath::Max(0.0f, HeldSeconds),
			ControllerSpaceInput,
			bHasMovementInput);
	}

	return true;
}

void UMVInputManagerComponent::UpdateActionMovementInput(const FVector WorldMovementInput)
{
	const FVector2D ControllerSpaceInput = ResolveControllerSpaceInputFromWorldDirection(WorldMovementInput);
	if (ControllerSpaceInput.SizeSquared() < FMath::Square(FMath::Max(0.0f, ActionInputDeadZone)))
	{
		return;
	}

	if (CachedActionControllerSpaceInputFrame == GFrameCounter)
	{
		CachedActionControllerSpaceInput = ClampActionControllerSpaceInput(
			CachedActionControllerSpaceInput + ControllerSpaceInput);
	}
	else
	{
		CachedActionControllerSpaceInput = ControllerSpaceInput;
	}
	CachedActionControllerSpaceInputFrame = GFrameCounter;
	OnActionMovementInputUpdated.Broadcast(CachedActionControllerSpaceInput, true);

	if (IsRecoveryEscapeWindowOpen())
	{
		TryConsumeRecoveryEscapeInput();
	}
}

bool UMVInputManagerComponent::TryGetBufferedActionInput(
	FGameplayTag& OutActionInputTag,
	FVector2D& OutControllerSpaceInput,
	bool& bOutHasMovementInput) const
{
	OutActionInputTag = FGameplayTag();
	OutControllerSpaceInput = FVector2D::ZeroVector;
	bOutHasMovementInput = false;

	if (BufferedActionInput.Kind != EMVBufferedActionInputKind::Instant
		|| !BufferedActionInput.ActionInputTag.IsValid())
	{
		return false;
	}

	// 입력 후 너무 오래 지난 버퍼는 현재 조작 의도로 보기 어려워 recovery window에서 소비하지 않는다.
	if (GetBufferedActionInputAgeSeconds() > FMath::Max(0.0f, ActionInputBufferMaxAgeSeconds))
	{
		return false;
	}

	OutActionInputTag = BufferedActionInput.ActionInputTag;
	OutControllerSpaceInput = BufferedActionInput.ControllerSpaceInput;
	bOutHasMovementInput = BufferedActionInput.bHasMovementInput;
	return true;
}

void UMVInputManagerComponent::BeginGameplayInputBlock()
{
	++GameplayInputBlockCount;
	ClearBufferedActionInput();
	CachedActionControllerSpaceInput = FVector2D::ZeroVector;
}

void UMVInputManagerComponent::EndGameplayInputBlock()
{
	GameplayInputBlockCount = FMath::Max(0, GameplayInputBlockCount - 1);
	ClearBufferedActionInput();
}

void UMVInputManagerComponent::ClearBufferedActionInput()
{
	BufferedActionInput.Reset();
}

void UMVInputManagerComponent::RegisterActionInputHandler(UObject* HandlerObject, const int32 Priority)
{
	if (!HandlerObject || !Cast<IMVActionInputHandlerInterface>(HandlerObject))
	{
		return;
	}

	ActionInputHandlers.RemoveAll(
		[HandlerObject](const FMVActionInputHandlerEntry& Entry)
		{
			return !Entry.HandlerObject.IsValid() || Entry.HandlerObject.Get() == HandlerObject;
		});

	FMVActionInputHandlerEntry Entry;
	Entry.HandlerObject = HandlerObject;
	Entry.Priority = Priority;
	Entry.RegistrationOrder = NextActionInputHandlerOrder++;
	ActionInputHandlers.Add(Entry);
	SortActionInputHandlers();
}

void UMVInputManagerComponent::UnregisterActionInputHandler(const UObject* HandlerObject)
{
	if (!HandlerObject)
	{
		return;
	}

	ActionInputHandlers.RemoveAll(
		[HandlerObject](const FMVActionInputHandlerEntry& Entry)
		{
			return !Entry.HandlerObject.IsValid() || Entry.HandlerObject.Get() == HandlerObject;
		});
}

bool UMVInputManagerComponent::TryGetRecentActionMovementInput(FVector2D& OutControllerSpaceInput) const
{
	OutControllerSpaceInput = FVector2D::ZeroVector;

	const uint64 CurrentFrame = GFrameCounter;
	if (CachedActionControllerSpaceInputFrame <= CurrentFrame)
	{
		// 오래된 방향 입력은 사용자가 지금 의도한 Escape 방향이 아닐 수 있으므로 무시한다.
		const uint64 FrameAge = CurrentFrame - CachedActionControllerSpaceInputFrame;
		if (FrameAge <= static_cast<uint64>(FMath::Max(0, ActionInputMaxFrameAge))
			&& !CachedActionControllerSpaceInput.IsNearlyZero())
		{
			OutControllerSpaceInput = CachedActionControllerSpaceInput;
			return true;
		}
	}

	const AMVCharacterBase* Character = OwnerCharacter.Get();
	if (!Character)
	{
		Character = Cast<AMVCharacterBase>(GetOwner());
	}

	return Character
		&& Character->TryGetControllerSpaceMovementInput(
			OutControllerSpaceInput,
			FMath::Max(0, ActionInputMaxFrameAge));
}

EMVActionInputDirection UMVInputManagerComponent::ResolveActionInputDirection(
	const FVector2D ControllerSpaceInput) const
{
	const FVector2D ClampedInput = ClampActionControllerSpaceInput(ControllerSpaceInput);
	if (ClampedInput.SizeSquared() < FMath::Square(FMath::Max(0.0f, ActionInputDeadZone)))
	{
		return EMVActionInputDirection::None;
	}

	if (FMath::Abs(ClampedInput.X) >= FMath::Abs(ClampedInput.Y))
	{
		return ClampedInput.X >= 0.0f
			? EMVActionInputDirection::Forward
			: EMVActionInputDirection::Back;
	}

	return ClampedInput.Y >= 0.0f
		? EMVActionInputDirection::Right
		: EMVActionInputDirection::Left;
}

void UMVInputManagerComponent::BeginMovementInputBlock()
{
	++MovementInputBlockCount;
}

void UMVInputManagerComponent::EndMovementInputBlock()
{
	const bool bWasBlocked = MovementInputBlockCount > 0;
	MovementInputBlockCount = FMath::Max(0, MovementInputBlockCount - 1);
}

bool UMVInputManagerComponent::IsMovementInputBlocked() const
{
	return MovementInputBlockCount > 0 || IsGameplayInputBlocked();
}

void UMVInputManagerComponent::BeginRecoveryEscapeWindow()
{
	if (bEarlyRecoveryEscapeWindowPending)
	{
		// 앞당겨 연 window를 노티파이가 이어받는다. 카운트는 이미 올라가 있다.
		bEarlyRecoveryEscapeWindowPending = false;
		return;
	}

	const bool bWasOpen = IsRecoveryEscapeWindowOpen();
	++RecoveryEscapeWindowCount;
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s WindowBegin Count=%d BufferKind=%d BufferTag=%s BufferAge=%llu BufferAgeSec=%.3f"),
		GFrameCounter, *GetNameSafe(GetOwner()), RecoveryEscapeWindowCount,
		static_cast<int32>(BufferedActionInput.Kind), *BufferedActionInput.ActionInputTag.ToString(),
		BufferedActionInput.Kind != EMVBufferedActionInputKind::None ? GFrameCounter - BufferedActionInput.Frame : 0ull,
		BufferedActionInput.Kind != EMVBufferedActionInputKind::None ? GetBufferedActionInputAgeSeconds() : 0.0);
	if (!bWasOpen)
	{
		RecoveryEscapeWindowOpenedWorldTime = GetInputWorldTimeSeconds();
		OnRecoveryEscapeWindowChanged.Broadcast(true);
		TryConsumeRecoveryEscapeInput();
	}
}

void UMVInputManagerComponent::EndRecoveryEscapeWindow()
{
	const bool bWasOpen = IsRecoveryEscapeWindowOpen();
	if (RecoveryEscapeWindowCount <= 0)
	{
		RecoveryEscapeWindowCount = 0;
		return;
	}

	RecoveryEscapeWindowCount = FMath::Max(0, RecoveryEscapeWindowCount - 1);
	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s WindowEnd Count=%d"),
		GFrameCounter, *GetNameSafe(GetOwner()), RecoveryEscapeWindowCount);
	if (bWasOpen && !IsRecoveryEscapeWindowOpen())
	{
		OnRecoveryEscapeWindowChanged.Broadcast(false);
	}
}

bool UMVInputManagerComponent::TryRouteActionInput(
	const FGameplayTag ActionInputTag,
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput)
{
	if (!ActionInputTag.IsValid())
	{
		return false;
	}

	CompactActionInputHandlers();
	for (const FMVActionInputHandlerEntry& Entry : ActionInputHandlers)
	{
		UObject* HandlerObject = Entry.HandlerObject.Get();
		IMVActionInputHandlerInterface* Handler = Cast<IMVActionInputHandlerInterface>(HandlerObject);
		if (!Handler)
		{
			continue;
		}

		if (Handler->TryHandleActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput))
		{
			return true;
		}
	}

	return false;
}

void UMVInputManagerComponent::BufferInstantActionInput(
	const FGameplayTag ActionInputTag,
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput)
{
	BufferedActionInput.Reset();
	BufferedActionInput.Kind = EMVBufferedActionInputKind::Instant;
	BufferedActionInput.ActionInputTag = ActionInputTag;
	BufferedActionInput.ControllerSpaceInput = ControllerSpaceInput;
	BufferedActionInput.Frame = GFrameCounter;
	BufferedActionInput.WorldTime = GetInputWorldTimeSeconds();
	BufferedActionInput.bHasMovementInput = bHasMovementInput;
}

bool UMVInputManagerComponent::TryRouteHoldActionInput(
	const FGameplayTag ActionInputTag,
	const EMVActionInputPhase Phase,
	const float HeldSeconds,
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput)
{
	if (!ActionInputTag.IsValid())
	{
		return false;
	}

	CompactActionInputHandlers();
	for (const FMVActionInputHandlerEntry& Entry : ActionInputHandlers)
	{
		UObject* HandlerObject = Entry.HandlerObject.Get();
		IMVActionInputHandlerInterface* Handler = Cast<IMVActionInputHandlerInterface>(HandlerObject);
		if (!Handler)
		{
			continue;
		}

		if (Handler->TryHandleHoldActionInput(
			ActionInputTag,
			Phase,
			HeldSeconds,
			ControllerSpaceInput,
			bHasMovementInput))
		{
			return true;
		}
	}

	return false;
}

void UMVInputManagerComponent::BufferHoldActionInput(
	const FGameplayTag ActionInputTag,
	const EMVActionInputPhase Phase,
	const float /*HeldSeconds*/,
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput)
{
	if (!ActionInputTag.IsValid())
	{
		return;
	}

	const bool bSameBufferedInput = BufferedActionInput.Kind == EMVBufferedActionInputKind::Hold
		&& BufferedActionInput.ActionInputTag.MatchesTagExact(ActionInputTag);
	if (!bSameBufferedInput && Phase != EMVActionInputPhase::Started)
	{
		return;
	}

	if (Phase == EMVActionInputPhase::Started)
	{
		BufferedActionInput.Reset();
		BufferedActionInput.Kind = EMVBufferedActionInputKind::Hold;
		BufferedActionInput.ActionInputTag = ActionInputTag;
		BufferedActionInput.ControllerSpaceInput = ControllerSpaceInput;
		BufferedActionInput.Frame = GFrameCounter;
		BufferedActionInput.WorldTime = GetInputWorldTimeSeconds();
		BufferedActionInput.bHasMovementInput = bHasMovementInput;
	}

	if (BufferedActionInput.Kind != EMVBufferedActionInputKind::Hold
		|| !BufferedActionInput.ActionInputTag.MatchesTagExact(ActionInputTag))
	{
		return;
	}

	BufferedActionInput.ControllerSpaceInput = ControllerSpaceInput;
	BufferedActionInput.Frame = GFrameCounter;
	BufferedActionInput.WorldTime = GetInputWorldTimeSeconds();
	BufferedActionInput.bHasMovementInput = bHasMovementInput;

	if (Phase == EMVActionInputPhase::Started)
	{
		BufferedActionInput.bHoldReleased = false;
		BufferedActionInput.bHoldCanceled = false;
	}

	if (Phase == EMVActionInputPhase::Completed || Phase == EMVActionInputPhase::Canceled)
	{
		BufferedActionInput.bHoldReleased = true;
		BufferedActionInput.bHoldCanceled = Phase == EMVActionInputPhase::Canceled;
	}
}

bool UMVInputManagerComponent::TryRouteBufferedActionInput()
{
	FGameplayTag ActionInputTag;
	FVector2D ControllerSpaceInput = FVector2D::ZeroVector;
	bool bHasMovementInput = false;
	if (!TryGetBufferedActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput))
	{
		return false;
	}

	if (!TryRouteActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput))
	{
		return false;
	}

	ClearBufferedActionInput();
	return true;
}

bool UMVInputManagerComponent::TryRouteBufferedHoldActionInput()
{
	if (BufferedActionInput.Kind != EMVBufferedActionInputKind::Hold
		|| !BufferedActionInput.ActionInputTag.IsValid())
	{
		return false;
	}

	if (GetBufferedActionInputAgeSeconds() > FMath::Max(0.0f, ActionInputBufferMaxAgeSeconds))
	{
		ClearBufferedActionInput();
		return false;
	}

	const FGameplayTag ActionInputTag = BufferedActionInput.ActionInputTag;
	const FVector2D ControllerSpaceInput = BufferedActionInput.ControllerSpaceInput;
	const bool bHasMovementInput = BufferedActionInput.bHasMovementInput;
	const bool bWasReleased = BufferedActionInput.bHoldReleased;

	if (BufferedActionInput.bHoldCanceled)
	{
		ClearBufferedActionInput();
		return false;
	}

	if (bWasReleased)
	{
		if (!TryRouteActionInput(ActionInputTag, ControllerSpaceInput, bHasMovementInput))
		{
			return false;
		}

		ClearBufferedActionInput();
		return true;
	}

	if (!TryRouteHoldActionInput(
		ActionInputTag,
		EMVActionInputPhase::Started,
		0.0f,
		ControllerSpaceInput,
		bHasMovementInput))
	{
		return false;
	}

	ClearBufferedActionInput();
	return true;
}

bool UMVInputManagerComponent::TryRouteRecoveryWindowOpened()
{
	CompactActionInputHandlers();
	for (const FMVActionInputHandlerEntry& Entry : ActionInputHandlers)
	{
		UObject* HandlerObject = Entry.HandlerObject.Get();
		IMVActionInputHandlerInterface* Handler = Cast<IMVActionInputHandlerInterface>(HandlerObject);
		if (!Handler)
		{
			continue;
		}

		if (Handler->TryHandleRecoveryWindowOpened())
		{
			return true;
		}
	}

	return false;
}

bool UMVInputManagerComponent::TryConsumeRecoveryEscapeInput()
{
	if (IsGameplayInputBlocked()) return false;
	if (!IsRecoveryEscapeWindowOpen())
	{
		return false;
	}

	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	if (TryRouteBufferedHoldActionInput())
	{
		UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s Consume=BufferedHold"), GFrameCounter, *GetNameSafe(GetOwner()));
		return true;
	}

	if (TryRouteBufferedActionInput())
	{
		UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s Consume=BufferedInstant"), GFrameCounter, *GetNameSafe(GetOwner()));
		return true;
	}

	if (TryRouteRecoveryWindowOpened())
	{
		UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s Consume=WindowOpenedHandler"), GFrameCounter, *GetNameSafe(GetOwner()));
		return true;
	}

	// 아직 유효한 액션 버퍼가 handler에게 거부됐다면 이동 캔슬로 버퍼 의도를 덮어쓰지 않고 다음 프레임에 재시도한다.
	if (HasLiveBufferedActionInput())
	{
		return false;
	}

	// 누르고 있는 액션 입력은 탭·차지 판정 중이므로 이동 캔슬로 몽타주를 끊지 않는다.
	if (HeldActionInputTag.IsValid())
	{
		return false;
	}

	return TryCancelActiveActionForRecoveryEscape(EMVRecoveryEscapeCancelTrigger::MovementInput);
}

bool UMVInputManagerComponent::TryCancelActiveActionForRecoveryEscape(
	const EMVRecoveryEscapeCancelTrigger CancelTrigger)
{
	switch (CancelTrigger)
	{
	case EMVRecoveryEscapeCancelTrigger::MovementInput:
		return TryCancelActiveActionToLocomotionForRecoveryEscape();
	default:
		return false;
	}
}

bool UMVInputManagerComponent::TryCancelActiveActionToLocomotionForRecoveryEscape()
{
	if (!IsRecoveryEscapeWindowOpen()
		|| !CanUseRecoveryEscapeCancelTrigger(EMVRecoveryEscapeCancelTrigger::MovementInput))
	{
		return false;
	}

	AMVCharacterBase* Character = OwnerCharacter.Get();
	if (!Character)
	{
		Character = Cast<AMVCharacterBase>(GetOwner());
	}

	UMVActionComponent* ActionComponent = Character ? Character->ActionComponent : nullptr;
	if (!ActionComponent
		|| !ActionComponent->IsActionRunning()
		|| !ActionComponent->CanInterruptActiveAction())
	{
		return false;
	}

	// TODO(EscapeTrace): 이동 중 연격 run 포즈 혼입 조사용 임시 로그
	UE_LOG(LogTemp, Warning, TEXT("[EscapeTrace] F=%llu %s Consume=MovementCancel SinceOpen=%.3f Montage=%s ActionId=%d BlendOut=%.2f BufferKind=%d BufferTag=%s"),
		GFrameCounter, *GetNameSafe(Character), GetInputWorldTimeSeconds() - RecoveryEscapeWindowOpenedWorldTime,
		*GetNameSafe(ActionComponent->GetActiveActionMontage()),
		ActionComponent->GetActiveActionInstanceId(), RecoveryLocomotionCancelBlendOutTime,
		static_cast<int32>(BufferedActionInput.Kind), *BufferedActionInput.ActionInputTag.ToString());
	ClearBufferedActionInput();
	ActionComponent->CancelActiveAction(RecoveryLocomotionCancelBlendOutTime);
	return true;
}

bool UMVInputManagerComponent::CanUseRecoveryEscapeCancelTrigger(
	const EMVRecoveryEscapeCancelTrigger CancelTrigger) const
{
	switch (CancelTrigger)
	{
	case EMVRecoveryEscapeCancelTrigger::MovementInput:
		return bAllowMovementInputRecoveryCancel
			&& HasRecoveryLocomotionCancelDelayElapsed()
			&& HasRecentRecoveryMovementInput();
	default:
		return false;
	}
}

bool UMVInputManagerComponent::HasRecentRecoveryMovementInput() const
{
	FVector2D ControllerSpaceInput = FVector2D::ZeroVector;
	return TryGetRecentActionMovementInput(ControllerSpaceInput)
		&& ResolveActionInputDirection(ControllerSpaceInput) != EMVActionInputDirection::None;
}

bool UMVInputManagerComponent::HasRecoveryLocomotionCancelDelayElapsed() const
{
	return GetInputWorldTimeSeconds() - RecoveryEscapeWindowOpenedWorldTime
		>= static_cast<double>(FMath::Max(0.0f, RecoveryLocomotionCancelDelay));
}

bool UMVInputManagerComponent::HasLiveBufferedActionInput() const
{
	return BufferedActionInput.Kind != EMVBufferedActionInputKind::None
		&& BufferedActionInput.ActionInputTag.IsValid()
		&& !BufferedActionInput.bHoldCanceled
		&& GetBufferedActionInputAgeSeconds() <= FMath::Max(0.0f, ActionInputBufferMaxAgeSeconds);
}

double UMVInputManagerComponent::GetBufferedActionInputAgeSeconds() const
{
	return FMath::Max(0.0, GetInputWorldTimeSeconds() - BufferedActionInput.WorldTime);
}

double UMVInputManagerComponent::GetInputWorldTimeSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

void UMVInputManagerComponent::SortActionInputHandlers()
{
	ActionInputHandlers.Sort(
		[](const FMVActionInputHandlerEntry& Left, const FMVActionInputHandlerEntry& Right)
		{
			if (Left.Priority != Right.Priority)
			{
				return Left.Priority > Right.Priority;
			}

			return Left.RegistrationOrder < Right.RegistrationOrder;
		});
}

void UMVInputManagerComponent::CompactActionInputHandlers()
{
	ActionInputHandlers.RemoveAll(
		[](const FMVActionInputHandlerEntry& Entry)
		{
			return !Entry.HandlerObject.IsValid()
				|| !Cast<IMVActionInputHandlerInterface>(Entry.HandlerObject.Get());
		});
}

void UMVInputManagerComponent::BeginEarlyRecoveryEscapeWindow()
{
	if (bEarlyRecoveryEscapeWindowPending)
	{
		return;
	}

	BeginRecoveryEscapeWindow();
	bEarlyRecoveryEscapeWindowPending = true;
}

void UMVInputManagerComponent::CancelEarlyRecoveryEscapeWindow()
{
	if (!bEarlyRecoveryEscapeWindowPending)
	{
		return;
	}

	bEarlyRecoveryEscapeWindowPending = false;
	EndRecoveryEscapeWindow();
}

bool UMVInputManagerComponent::IsRecoveryEscapeWindowOpen() const
{
	return RecoveryEscapeWindowCount > 0;
}

float UMVInputManagerComponent::GetRecoveryEscapeWindowElapsedSeconds() const
{
	return IsRecoveryEscapeWindowOpen()
		? static_cast<float>(GetInputWorldTimeSeconds() - RecoveryEscapeWindowOpenedWorldTime)
		: -1.0f;
}

void UMVInputManagerComponent::ResetNotifyState()
{
	const bool bWasRecoveryEscapeWindowOpen = IsRecoveryEscapeWindowOpen();
	MovementInputBlockCount = 0;
	RecoveryEscapeWindowCount = 0;
	bEarlyRecoveryEscapeWindowPending = false;
	if (bWasRecoveryEscapeWindowOpen)
	{
		OnRecoveryEscapeWindowChanged.Broadcast(false);
	}
}

void UMVInputManagerComponent::CacheOwnerReferences()
{
	OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
}

void UMVInputManagerComponent::HandleOwnerMovementInput(const FVector& MovementInputDirection)
{
	UpdateActionMovementInput(MovementInputDirection);
}

FVector2D UMVInputManagerComponent::ResolveControllerSpaceInputFromWorldDirection(
	const FVector& WorldMovementInput) const
{
	const AMVCharacterBase* Character = OwnerCharacter.Get();
	if (!Character)
	{
		Character = Cast<AMVCharacterBase>(GetOwner());
	}

	const FVector WorldInput2D(WorldMovementInput.X, WorldMovementInput.Y, 0.0f);
	if (!Character || WorldInput2D.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}

	const FRotator ReferenceRotation = Character->ResolveMovementInputReferenceRotation();
	const FVector ForwardVector = FRotationMatrix(ReferenceRotation).GetUnitAxis(EAxis::X).GetSafeNormal2D();
	const FVector RightVector = FRotationMatrix(ReferenceRotation).GetUnitAxis(EAxis::Y).GetSafeNormal2D();
	const FVector NormalizedWorldInput = WorldInput2D.GetSafeNormal2D();
	return ClampActionControllerSpaceInput(FVector2D(
		FVector::DotProduct(NormalizedWorldInput, ForwardVector),
		FVector::DotProduct(NormalizedWorldInput, RightVector)));
}

void UMVInputManagerComponent::BuildActionInputSnapshot(
	FVector2D& OutControllerSpaceInput,
	bool& bOutHasMovementInput) const
{
	OutControllerSpaceInput = FVector2D::ZeroVector;
	bool bHasCurrentMovementInput = false;
	if (const AMVCharacterBase* Character = OwnerCharacter.Get())
	{
		bHasCurrentMovementInput = Character->TryGetControllerSpaceMovementInput(OutControllerSpaceInput, 1);
	}

	const uint64 CurrentFrame = GFrameCounter;
	if (!bHasCurrentMovementInput
		&& CachedActionControllerSpaceInputFrame == CurrentFrame
		&& !CachedActionControllerSpaceInput.IsNearlyZero())
	{
		OutControllerSpaceInput = CachedActionControllerSpaceInput;
		bHasCurrentMovementInput = true;
	}

	bOutHasMovementInput = bHasCurrentMovementInput
		&& ResolveActionInputDirection(OutControllerSpaceInput) != EMVActionInputDirection::None;
}

FVector2D UMVInputManagerComponent::ClampActionControllerSpaceInput(FVector2D Input)
{
	const float SizeSquared = Input.SizeSquared();
	if (SizeSquared <= 1.0f)
	{
		return Input;
	}

	return Input / FMath::Sqrt(SizeSquared);
}
