#include "Character/PC/Dodge/MVPlayerDodge.h"
#include "Animation/AnimMontage.h"
#include "Animation/NotifyStates/MVAnimNotifyState_Invincible.h"

#include "Character/MVCharacterBase.h"
#include "Character/PC/MVPlayerCharacter.h"
#include "Chooser.h"
#include "Components/MVActionComponent.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVInputManagerComponent.h"
#include "Components/MVStatComponent.h"
#include "DataAsset/MVLocomotionStanceData.h"
#include "Engine/DataTable.h"
#include "EngineUtils.h"
#include "LockOnTargetComponent.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tables/MVTableManager.h"
#include "Tags/MVGameplayTags.h"



DEFINE_LOG_CATEGORY_STATIC(LogMVPlayerDodge, Log, All);

namespace
{
FString MVDodgeBuildAvailableRowNameLog(const UDataTable& DataTable)
{
	TArray<FString> RowNames;
	for (const FName RowName : DataTable.GetRowNames())
	{
		RowNames.Add(RowName.ToString());
	}

	RowNames.Sort();
	if (RowNames.IsEmpty())
	{
		return TEXT("<empty>");
	}

	constexpr int32 MaxLoggedRowCount = 16;
	TArray<FString> LoggedRowNames;
	const int32 LoggedCount = FMath::Min(RowNames.Num(), MaxLoggedRowCount);
	for (int32 Index = 0; Index < LoggedCount; ++Index)
	{
		LoggedRowNames.Add(RowNames[Index]);
	}

	FString Result = FString::Join(LoggedRowNames, TEXT(", "));
	if (RowNames.Num() > MaxLoggedRowCount)
	{
		Result += FString::Printf(TEXT(", ... (+%d more)"), RowNames.Num() - MaxLoggedRowCount);
	}
	return Result;
}

FString DodgeCharacterIndexCodeToTableToken(const FGameplayTag CharacterIndexCode)
{
	if (!CharacterIndexCode.IsValid())
	{
		return FString();
	}

	FString Token = CharacterIndexCode.GetTagName().ToString();
	int32 LastDotIndex = INDEX_NONE;
	if (Token.FindLastChar(TEXT('.'), LastDotIndex))
	{
		Token.RightChopInline(LastDotIndex + 1);
	}
	return Token;
}

FString DodgeEquippedStyleToRowToken(const EMVEquippedStyle EquippedStyle)
{
	switch (EquippedStyle)
	{
	case EMVEquippedStyle::OneHand:
		return TEXT("1H");
	case EMVEquippedStyle::BareHand:
		return TEXT("BH");
	case EMVEquippedStyle::TwoHand:
		return TEXT("2H");
	case EMVEquippedStyle::DualWield:
		return TEXT("DW");
	}
	return FString();
}

FString DodgeDirectionToRowToken(const ELocomotionDirection Direction)
{
	switch (Direction)
	{
	case ELocomotionDirection::B:
		return TEXT("B");
	case ELocomotionDirection::L:
		return TEXT("L");
	case ELocomotionDirection::R:
		return TEXT("R");
	case ELocomotionDirection::F:
	default:
		return TEXT("F");
	}
}

FVector2D DodgeClampControllerSpaceInput(const FVector2D& Input)
{
	const float SizeSquared = Input.SizeSquared();
	if (SizeSquared <= 1.0f)
	{
		return Input;
	}

	return Input / FMath::Sqrt(SizeSquared);
}

FRotator MakeYawRotationFromDirection(const FVector& Direction)
{
	return FRotator(0.0f, Direction.Rotation().Yaw, 0.0f);
}

FVector NormalizeMovementInputDirection(const FVector& Direction)
{
	const FVector Direction2D(Direction.X, Direction.Y, 0.0f);
	return Direction2D.IsNearlyZero()
		? FVector::ZeroVector
		: Direction2D.GetSafeNormal2D();
}

bool IsDiagonalDodgeDirection(const ELocomotionDirection Direction)
{
	return Direction == ELocomotionDirection::FL
		|| Direction == ELocomotionDirection::FR
		|| Direction == ELocomotionDirection::BL
		|| Direction == ELocomotionDirection::BR;
}

bool IsBackwardDiagonalDodgeDirection(const ELocomotionDirection Direction)
{
	return Direction == ELocomotionDirection::BL
		|| Direction == ELocomotionDirection::BR;
}

ELocomotionDirection ResolveDodgeEightWayDirection(const float MoveDirectionAngle)
{
	const float AbsAngle = FMath::Abs(MoveDirectionAngle);

	if (AbsAngle >= 157.5f)
	{
		return ELocomotionDirection::B;
	}

	if (AbsAngle >= 112.5f)
	{
		return MoveDirectionAngle >= 0.0f
			? ELocomotionDirection::BR
			: ELocomotionDirection::BL;
	}

	if (AbsAngle <= 22.5f)
	{
		return ELocomotionDirection::F;
	}

	if (AbsAngle <= 67.5f)
	{
		return MoveDirectionAngle >= 0.0f
			? ELocomotionDirection::FR
			: ELocomotionDirection::FL;
	}

	return MoveDirectionAngle >= 0.0f
		? ELocomotionDirection::R
		: ELocomotionDirection::L;
}

ELocomotionDirection DodgeResolveDirectionFromControllerSpaceInput(const FVector2D& ControllerSpaceInput)
{
	if (ControllerSpaceInput.IsNearlyZero())
	{
		return ELocomotionDirection::F;
	}

	const FVector2D NormalizedInput = ControllerSpaceInput.GetSafeNormal();
	const float DirectionAngle = FMath::RadiansToDegrees(FMath::Atan2(NormalizedInput.Y, NormalizedInput.X));
	return ResolveDodgeEightWayDirection(DirectionAngle);
}

FVector GetReferenceForwardVector(const FRotator& ReferenceRotation)
{
	return FRotationMatrix(ReferenceRotation).GetUnitAxis(EAxis::X).GetSafeNormal2D();
}

FVector GetReferenceRightVector(const FRotator& ReferenceRotation)
{
	return FRotationMatrix(ReferenceRotation).GetUnitAxis(EAxis::Y).GetSafeNormal2D();
}

FVector ResolveDirectionVectorFromReferenceRotation(
	const ELocomotionDirection Direction,
	const FRotator& ReferenceRotation)
{
	const FVector ForwardVector = GetReferenceForwardVector(ReferenceRotation);
	const FVector RightVector = GetReferenceRightVector(ReferenceRotation);

	switch (Direction)
	{
	case ELocomotionDirection::FR:
		return (ForwardVector + RightVector).GetSafeNormal2D();
	case ELocomotionDirection::R:
		return RightVector;
	case ELocomotionDirection::BR:
		return (-ForwardVector + RightVector).GetSafeNormal2D();
	case ELocomotionDirection::B:
		return -ForwardVector;
	case ELocomotionDirection::BL:
		return (-ForwardVector - RightVector).GetSafeNormal2D();
	case ELocomotionDirection::L:
		return -RightVector;
	case ELocomotionDirection::FL:
		return (ForwardVector - RightVector).GetSafeNormal2D();
	case ELocomotionDirection::F:
	default:
		return ForwardVector;
	}
}

FVector DodgeResolveWorldDirectionFromControllerSpaceInput(
	const FVector2D& ControllerSpaceInput,
	const FRotator& ReferenceRotation)
{
	if (ControllerSpaceInput.IsNearlyZero())
	{
		return FVector::ZeroVector;
	}

	const FVector ForwardVector = GetReferenceForwardVector(ReferenceRotation);
	const FVector RightVector = GetReferenceRightVector(ReferenceRotation);
	return (ForwardVector * ControllerSpaceInput.X + RightVector * ControllerSpaceInput.Y).GetSafeNormal2D();
}

FVector2D DodgeResolveControllerSpaceInputFromWorldDirection(
	const FVector& WorldDirection,
	const FRotator& ReferenceRotation)
{
	const FVector WorldDirection2D = NormalizeMovementInputDirection(WorldDirection);
	if (WorldDirection2D.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}

	return DodgeClampControllerSpaceInput(FVector2D(
		FVector::DotProduct(WorldDirection2D, GetReferenceForwardVector(ReferenceRotation)),
		FVector::DotProduct(WorldDirection2D, GetReferenceRightVector(ReferenceRotation))));
}

FRotator ResolveStrafeReferenceRotation(const AMVCharacterBase& OwnerCharacter)
{
	// ∂Ùø¬ ¡ﬂø°¥¬ ƒ´∏ﬁ∂Û ¥ÎΩ≈ ¥ÎªÛ πÊ«‚¿ª æ’¿∏∑Œ ªÔ¥¬¥Ÿ. ±Ÿ∞≈∏Æø°º≠ ƒ´∏ﬁ∂Û √‡∞˙ ¥ÎªÛ πÊ«‚¿Ã √÷¥Î 30°∆ π˙æÓ¡Æ ¥Î∞¢°§¡¬øÏ »∏««∞° ¥ÎªÛ ±‚¡ÿ¿∏∑Œ ∆≤æÓ¡ˆ±‚ ∂ßπÆ
	const ULockOnTargetComponent* LockOn = OwnerCharacter.FindComponentByClass<ULockOnTargetComponent>();
	const AActor* Target = LockOn && LockOn->IsTargetLocked() ? LockOn->GetTargetActor() : nullptr;
	if (Target)
	{
		const FVector ToTarget = (Target->GetActorLocation() - OwnerCharacter.GetActorLocation()).GetSafeNormal2D();
		if (!ToTarget.IsNearlyZero())
		{
			return FRotator(0.0f, ToTarget.Rotation().Yaw, 0.0f);
		}
	}
	return OwnerCharacter.ResolveMovementInputReferenceRotation();
}

FVector ResolveDodgeFacingDirection(
	const FVector& MovementInputDirection,
	const FVector& ReferenceForwardDirection,
	const bool bHasMovementInput,
	const bool bFreeDodge,
	const ELocomotionDirection InputDirection)
{
	if (!bHasMovementInput)
	{
		return FVector::ZeroVector;
	}

	if (bFreeDodge)
	{
		return MovementInputDirection;
	}

	if (IsBackwardDiagonalDodgeDirection(InputDirection))
	{
		return -MovementInputDirection;
	}

	if (IsDiagonalDodgeDirection(InputDirection))
	{
		return MovementInputDirection;
	}

	return ReferenceForwardDirection;
}

ELocomotionDirection ResolveDodgeChooserDirection(
	const bool bHasMovementInput,
	const ELocomotionDirection InputDirection)
{
	if (!bHasMovementInput)
	{
		return ELocomotionDirection::B;
	}

	switch (InputDirection)
	{
	case ELocomotionDirection::FL:
	case ELocomotionDirection::FR:
		return ELocomotionDirection::F;
	case ELocomotionDirection::BL:
	case ELocomotionDirection::BR:
		return ELocomotionDirection::B;
	default:
		return InputDirection;
	}
}
}

UMVPlayerDodge::UMVPlayerDodge()
{
}

UWorld* UMVPlayerDodge::GetWorld() const
{
	if (const AMVPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		return PlayerCharacter->GetWorld();
	}

	return Super::GetWorld();
}

void UMVPlayerDodge::Initialize(AMVPlayerCharacter& InOwnerCharacter)
{
	if (OwnerPlayerCharacter.IsValid())
	{
		Deinitialize();
	}

	OwnerPlayerCharacter = &InOwnerCharacter;
	InOwnerCharacter.OnMovementInputReceived.AddUObject(this, &UMVPlayerDodge::HandleOwnerMovementInput);

	if (UMVInputManagerComponent* InputManager = InOwnerCharacter.InputManagerComponent)
	{
		InputManager->RegisterActionInputHandler(this, MVActionInputHandlerPriorities::Dodge);
	}

	if (UMVActionComponent* ActionComponent = InOwnerCharacter.ActionComponent)
	{
		ActionComponent->OnActionEnded.RemoveDynamic(this, &UMVPlayerDodge::HandleActionEnded);
		ActionComponent->OnActionEnded.AddUniqueDynamic(this, &UMVPlayerDodge::HandleActionEnded);
	}
}

void UMVPlayerDodge::Deinitialize()
{
	AMVPlayerCharacter* PlayerCharacter = GetPlayerCharacter();
	if (!PlayerCharacter)
	{
		return;
	}

	PlayerCharacter->OnMovementInputReceived.RemoveAll(this);

	if (UMVInputManagerComponent* InputManager = PlayerCharacter->InputManagerComponent)
	{
		InputManager->UnregisterActionInputHandler(this);
	}

	if (UMVActionComponent* ActionComponent = PlayerCharacter->ActionComponent)
	{
		ActionComponent->OnActionEnded.RemoveDynamic(this, &UMVPlayerDodge::HandleActionEnded);
	}

	EndLockOnPawnRotationSuppressionForDodge();
	ActiveDodgeActionTableName = NAME_None;
	ActiveDodgeActionRowName = NAME_None;
	OwnerPlayerCharacter.Reset();
}

AMVPlayerCharacter* UMVPlayerDodge::GetPlayerCharacter() const
{
	return OwnerPlayerCharacter.Get();
}

UMVPlayerDodge::FMVDodgeInputContext UMVPlayerDodge::MakeDodgeInputContext(
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput) const
{
	FMVDodgeInputContext DodgeInput;

	AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	if (!OwnerCharacter)
	{
		return DodgeInput;
	}

	if (bHasMovementInput)
	{
		DodgeInput.ControllerSpaceInput = DodgeClampControllerSpaceInput(ControllerSpaceInput);
	}
	else if (CachedControllerSpaceMovementInputFrame == GFrameCounter
		&& !CachedControllerSpaceMovementInput.IsNearlyZero())
	{
		DodgeInput.ControllerSpaceInput = CachedControllerSpaceMovementInput;
	}

	DodgeInput.bHasMovementInput = !DodgeInput.ControllerSpaceInput.IsNearlyZero();

	// Todo: IsLying¿ª ∞Ì∑¡«ÿº≠ StrafeMode Ω√ DodgeøÕ ∞∞¿∫ DodgeInput¿ª ∏∏µÈ ºˆ ¿÷µµ∑œ «ÿæﬂ«‘. («ˆ¿Á¥¬ IsLying¿œ ∂ß DodgeInput¿Ã ∏∏µÈæÓ¡ˆ¡ˆ æ ¿Ω)
	//const bool bIsLying = OwnerCharacter->GetCharacterIsLying();
	const bool bFreeDodge = (DodgeInput.bHasMovementInput && !OwnerCharacter->CharacterInputState.WantsToStrafe && !OwnerCharacter->CharacterInputState.WantsToAim) /*|| bIsLying*/;
	const bool bStrafeDodge = (!bFreeDodge && (OwnerCharacter->CharacterInputState.WantsToStrafe || OwnerCharacter->CharacterInputState.WantsToAim)) /*|| bIsLying*/;
	const FRotator StrafeReferenceRotation = ResolveStrafeReferenceRotation(*OwnerCharacter);
	const FVector RawMovementDirection = DodgeResolveWorldDirectionFromControllerSpaceInput(
		DodgeInput.ControllerSpaceInput,
		StrafeReferenceRotation);

	DodgeInput.InputDirection = DodgeInput.bHasMovementInput
		? DodgeResolveDirectionFromControllerSpaceInput(DodgeInput.ControllerSpaceInput)
		: ELocomotionDirection::B;
	// ¥©øÓ ªÛ≈¬¥¬ æ◊≈Õ∏¶ ¿‘∑¬ πÊ«‚¿∏∑Œ µπ∏Æ¡ˆ æ ¿∏π«∑Œ ≈ª√‚ «‡ πÊ«‚¿ª «ˆ¿Á æ◊≈Õ ±‚¡ÿ¿∏∑Œ ¥ŸΩ√ ¿‚¥¬¥Ÿ
	if (DodgeInput.bHasMovementInput && OwnerCharacter->GetCharacterIsLying())
	{
		const FVector2D ActorSpaceInput = DodgeResolveControllerSpaceInputFromWorldDirection(
			RawMovementDirection,
			FRotator(0.0f, OwnerCharacter->GetActorRotation().Yaw, 0.0f));
		if (!ActorSpaceInput.IsNearlyZero())
		{
			DodgeInput.InputDirection = DodgeResolveDirectionFromControllerSpaceInput(ActorSpaceInput);
		}
	}
	DodgeInput.RowDirection = ResolveDodgeChooserDirection(
		DodgeInput.bHasMovementInput,
		DodgeInput.InputDirection);
	DodgeInput.bUsesStep = DodgeInput.bHasMovementInput && bStrafeDodge;
	DodgeInput.MovementDirection = DodgeInput.bUsesStep && !OwnerCharacter->GetCharacterIsLying()
		? ResolveDirectionVectorFromReferenceRotation(DodgeInput.InputDirection, StrafeReferenceRotation)
		: RawMovementDirection;

	const FVector ReferenceForwardDirection = GetReferenceForwardVector(StrafeReferenceRotation);
	DodgeInput.FacingDirection = ResolveDodgeFacingDirection(
		DodgeInput.MovementDirection,
		ReferenceForwardDirection,
		DodgeInput.bHasMovementInput,
		bFreeDodge,
		DodgeInput.InputDirection);

	return DodgeInput;
}

EMVDodgeKind UMVPlayerDodge::ResolvePlayerDodgeKind(const FMVDodgeInputContext& DodgeInput)
{
	if (!DodgeInput.bHasMovementInput)
	{
		return EMVDodgeKind::Backstep;
	}

	return DodgeInput.bUsesStep ? EMVDodgeKind::DirectionalStep : EMVDodgeKind::Roll;
}

void UMVPlayerDodge::ApplyDodgeInputContext(
	AMVCharacterBase& OwnerCharacter,
	const FMVDodgeInputContext& DodgeInput)
{
	if (!DodgeInput.FacingDirection.IsNearlyZero())
	{
		BeginLockOnPawnRotationSuppressionForDodge(OwnerCharacter);
		// Todo: MakeDodgeInputContextø°º≠ bIsLying¿ª ∞Ì∑¡«ÿº≠ StrafeMode Ω√ DodgeøÕ ∞∞¿∫ DodgeInput¿ª ∏∏µÈ ºˆ ¿÷µµ∑œ «ÿæﬂ«‘. («ˆ¿Á¥¬ IsLying¿œ ∂ß DodgeInput¿Ã ∏∏µÈæÓ¡ˆ¡ˆ æ ¿Ω)
		// «ˆ¿Á¥¬ ¿”Ω√∑Œ bIsLying¿œ ∂ß¥¬ SetActorRotation¿ª «œ¡ˆ æ µµ∑œ √≥∏Æ«‘.
		if(!OwnerCharacter.GetCharacterIsLying())
		{
			OwnerCharacter.SetActorRotation(MakeYawRotationFromDirection(DodgeInput.FacingDirection));
		}
		
		if (UCharacterMovementComponent* MovementComponent = OwnerCharacter.GetCharacterMovement())
		{
			MovementComponent->bUseControllerDesiredRotation = false;
			MovementComponent->bOrientRotationToMovement = false;
		}
	}
	ApplyDodgeChooserSnapshot(
		OwnerCharacter,
		DodgeInput.bHasMovementInput,
		DodgeInput.RowDirection,
		DodgeInput.MovementDirection);

	CachedControllerSpaceMovementInput = FVector2D::ZeroVector;
	CachedControllerSpaceMovementInputFrame = 0;
}

void UMVPlayerDodge::UpdateBufferedDodgeMovementInput(const FVector& MovementInputDirection)
{
	HandleOwnerMovementInput(MovementInputDirection);
}

void UMVPlayerDodge::CacheControllerSpaceMovementInput(const FVector2D& ControllerSpaceMovementInput)
{
	CachedControllerSpaceMovementInput = DodgeClampControllerSpaceInput(ControllerSpaceMovementInput);
	CachedControllerSpaceMovementInputFrame = GFrameCounter;
}

void UMVPlayerDodge::HandleOwnerMovementInput(const FVector& MovementInputDirection)
{
	const AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	FVector2D ControllerSpaceMovementInput = FVector2D::ZeroVector;
	if (OwnerCharacter)
	{
		if (!OwnerCharacter->TryGetControllerSpaceMovementInput(ControllerSpaceMovementInput, 0))
		{
			// ¿Ãµø ¿‘∑¬ ø˘µÂ πÊ«‚¿∫ ƒ´∏ﬁ∂Û ±‚¡ÿ¿∏∑Œ ∏∏µÈæÓ¡≥¿∏π«∑Œ ƒ´∏ﬁ∂Û ±‚¡ÿ¿∏∑Œ µ«µπ∑¡ ø¯∑° ¿‘∑¬¿ª æÚ¥¬¥Ÿ
			ControllerSpaceMovementInput = DodgeResolveControllerSpaceInputFromWorldDirection(
				MovementInputDirection,
				OwnerCharacter->ResolveMovementInputReferenceRotation());
		}
	}

	if (!ControllerSpaceMovementInput.IsNearlyZero())
	{
		CacheControllerSpaceMovementInput(ControllerSpaceMovementInput);
	}
}

void UMVPlayerDodge::BeginLockOnPawnRotationSuppressionForDodge(AMVCharacterBase& OwnerCharacter)
{
	if (bLockOnPawnRotationSuppressedForDodge)
	{
		return;
	}

	if (AMVPlayerCharacter* PlayerCharacter = Cast<AMVPlayerCharacter>(&OwnerCharacter))
	{
		PlayerCharacter->BeginLockOnPawnRotationSuppression();
		bLockOnPawnRotationSuppressedForDodge = true;
	}
}

void UMVPlayerDodge::EndLockOnPawnRotationSuppressionForDodge()
{
	if (!bLockOnPawnRotationSuppressedForDodge)
	{
		return;
	}

	if (AMVPlayerCharacter* PlayerCharacter = GetPlayerCharacter())
	{
		PlayerCharacter->EndLockOnPawnRotationSuppression();
	}
	bLockOnPawnRotationSuppressedForDodge = false;
}

bool UMVPlayerDodge::TryStartDodgeAction(const FMVDodgeInputContext& DodgeInput)
{
	AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	if (!OwnerCharacter)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("TryStartDodgeAction failed because owner is not AMVCharacterBase. Owner=%s."),
			*GetNameSafe(GetPlayerCharacter()));
		return false;
	}

	UMVActionComponent* ActionComponent = OwnerCharacter
		? OwnerCharacter->ActionComponent
		: nullptr;
	if (!ActionComponent)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("TryStartDodgeAction failed because ActionComponent is missing. Owner=%s."),
			*GetNameSafe(OwnerCharacter));
		return false;
	}
	UMVInputManagerComponent* InputManager = OwnerCharacter
		? OwnerCharacter->InputManagerComponent
		: nullptr;
	if (!InputManager)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("TryStartDodgeAction failed because InputManagerComponent is missing. Owner=%s."),
			*GetNameSafe(OwnerCharacter));
		return false;
	}


	const bool bActionRunning = ActionComponent->IsActionRunning();
	const bool bIsLying = OwnerCharacter->GetCharacterIsLying();
	const bool bCanTransitionCurrentAction = bIsLying || (bActionRunning && CanTransitionCurrentAction(*InputManager, *ActionComponent));

	// bIsLying == true ¿Ã∏È Escape Dodge ªÛ»≤ -> ¥©øˆ¿÷¥¬ ªÛ≈¬¥¬ Montage∞° Ω««‡µ«∞Ì ¿÷¥¬ ªÛ≈¬¿Ãπ«∑Œ µﬁ ¡∂∞«¿ª π´Ω√«ÿæﬂ Escape Dodge∞° Ω««‡µ… ºˆ ¿÷¿Ω
	// bIsLying == false ¿Ã∏È ¿œπ› Dodge ªÛ»≤ -> Montage∞° Ω««‡µ«∞Ì ¿÷¥¬ ªÛ≈¬¿Ã∏È Dodge∏¶ Ω««‡«“ ºˆ æ¯¿Ω
	// TODO(DodgeHitTrace): temporary dodge hit investigation log
	UE_LOG(LogTemp, Warning, TEXT("[DodgeHitTrace] F=%llu T=%.3f DodgeRequest Running=%d Lying=%d WindowOpen=%d Interruptible=%d ActiveRow=%s"),
		GFrameCounter, OwnerCharacter->GetWorld()->GetTimeSeconds(), bActionRunning ? 1 : 0, bIsLying ? 1 : 0,
		InputManager->IsRecoveryEscapeWindowOpen() ? 1 : 0, ActionComponent->CanInterruptActiveAction() ? 1 : 0,
		*ActionComponent->GetActiveActionRowName().ToString());
	if (bActionRunning && !bCanTransitionCurrentAction)
	{
		return false;
	}
	
	ApplyDodgeInputContext(*OwnerCharacter, DodgeInput);

	FMVDodgeActionRowHandle ActionRowHandle;
	if (!ResolveDodgeActionRowHandle(DodgeInput, ActionRowHandle))
	{
		UE_LOG(LogMVPlayerDodge, Warning, TEXT("TryStartDodgeAction failed because Dodge row handle was not resolved."));
		EndLockOnPawnRotationSuppressionForDodge();
		return false;
	}

	const FName ActionTableName = MakeDodgeActionTableName(ActionRowHandle.ActionRow.DataTable);
	const FName ActionRowName = ActionRowHandle.ActionRow.RowName;

	const FMVDodgeActionRow* DodgeActionRow = FindDodgeActionRow(ActionRowHandle.ActionRow);
	if (!DodgeActionRow)
	{
		EndLockOnPawnRotationSuppressionForDodge();
		return false;
	}

	float InstantCost = 0.0f;
	if (!CanConsumeDodgeCost(*DodgeActionRow, InstantCost))
	{
		EndLockOnPawnRotationSuppressionForDodge();
		return false;
	}

	const FName StartSection = ActionRowHandle.StartSection.IsNone()
		? DodgeActionRow->DefaultStartSection
		: ActionRowHandle.StartSection;
	const bool bStarted = bCanTransitionCurrentAction
		? ActionComponent->TryTransitionActionFromRowHandle(
			ActionRowHandle.ActionRow,
			StartSection,
			RecoveryDodgeTransitionBlendOutTime,
			EMVActionDomain::Dodge)
		: ActionComponent->TryStartActionFromRowHandle(
			ActionRowHandle.ActionRow,
			StartSection,
			0.1f,
			EMVActionDomain::Dodge);
	if (!bStarted)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("TryStartDodgeAction failed because ActionComponent rejected %s. Table=%s Row=%s StartSection=%s."),
			bCanTransitionCurrentAction ? TEXT("transition") : TEXT("start"),
			*ActionTableName.ToString(),
			*ActionRowName.ToString(),
			*StartSection.ToString());
		EndLockOnPawnRotationSuppressionForDodge();
		return false;
	}

	BeginLockOnPawnRotationSuppressionForDodge(*OwnerCharacter);
	if (!ConsumeDodgeCost(InstantCost))
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("TryStartDodgeAction started but failed to consume stamina, cancelling. Table=%s Row=%s."),
			*ActionTableName.ToString(),
			*ActionRowName.ToString());
		EndLockOnPawnRotationSuppressionForDodge();
		ActionComponent->CancelActiveAction(0.0f);
		return false;
	}

	ActiveDodgeActionTableName = ActionTableName;
	ActiveDodgeActionRowName = ActionRowName;
	// TODO(DodgeHitTrace): temporary dodge hit investigation log
	{
		float ToEnemyYaw = 0.0f;
		float EnemyDist = -1.0f;
		for (TActorIterator<AMVEnemy> It(OwnerCharacter->GetWorld()); It; ++It)
		{
			const FVector To = It->GetActorLocation() - OwnerCharacter->GetActorLocation();
			if (EnemyDist < 0.0f || To.Size2D() < EnemyDist) { EnemyDist = To.Size2D(); ToEnemyYaw = To.Rotation().Yaw; }
		}
		const float ControlYaw = OwnerCharacter->ResolveMovementInputReferenceRotation().Yaw;
		UE_LOG(LogTemp, Warning, TEXT("[DodgeHitTrace] F=%llu T=%.3f DodgeStarted Row=%s Section=%s Montage=%s Input=%s Input2D=(%.2f,%.2f) Strafe=%d ControlYaw=%.1f ToEnemyYaw=%.1f EnemyDist=%.0f ActorYaw=%.1f MoveDir=%s"),
			GFrameCounter, OwnerCharacter->GetWorld()->GetTimeSeconds(), *ActionRowName.ToString(), *StartSection.ToString(),
			*GetNameSafe(ActionComponent->GetActiveActionMontage()), *UEnum::GetValueAsString(DodgeInput.InputDirection),
			DodgeInput.ControllerSpaceInput.X, DodgeInput.ControllerSpaceInput.Y, DodgeInput.bUsesStep ? 1 : 0,
			ControlYaw, ToEnemyYaw, EnemyDist, OwnerCharacter->GetActorRotation().Yaw, *DodgeInput.MovementDirection.ToCompactString());
	}
	if (OwnerCharacter->CombatComponent)
	{
		OwnerCharacter->CombatComponent->NotifyDodgeStarted(
			ActionComponent->GetActiveActionInstanceId(),
			ResolvePlayerDodgeKind(DodgeInput));
	}
	return true;
}

bool UMVPlayerDodge::ResolveDodgeActionRowHandle(
	const FMVDodgeInputContext& DodgeInput,
	FMVDodgeActionRowHandle& OutActionRowHandle)
{
	OutActionRowHandle.Reset();

	// 1) ÌòÑÏû¨ Ïä§ÌÉ†Ïä§ ÌöåÌîº Ïä¨Î°Ø. ÎàÑÏö¥ ÏÉÅÌÉúÏùò ÌÉàÏ∂ú ÌöåÌîºÎäî ChooserÍ∞Ä ÏÜåÏú†ÌïòÎØÄÎ°ú Ï†úÏô∏
	if (TryResolveStanceDodgeActionRowHandle(DodgeInput, OutActionRowHandle))
	{
		return true;
	}

	// 2) Chooser. ÌñâÏù¥ Ïã§Ï†úÎ°ú ÏóÜÏúºÎ©¥ Îß®ÏÜê ÌñâÏúºÎ°ú ÎåÄÏ≤¥
	if (EvaluateDodgeChooserActionRowHandle(DodgeInput, OutActionRowHandle))
	{
		return IsDodgeActionRowAvailable(OutActionRowHandle)
			|| TryResolveBareHandDodgeActionRowHandle(DodgeInput, OutActionRowHandle);
	}

	if (!bUseNamingConventionWhenChooserUnavailable)
	{
		UE_LOG(LogMVPlayerDodge, Warning, TEXT("Dodge chooser did not resolve a row handle and naming fallback is disabled."));
		return false;
	}

	const AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	if (!OwnerCharacter)
	{
		return false;
	}

	const FGameplayTag CharacterIndexCode = OwnerCharacter->GetCharacterIndexCode();
	const FName ActionTableName = MakeDodgeActionTableName(CharacterIndexCode);
	const UMVTableManager* TableManager = UMVTableManager::Get(this);
	if (!TableManager)
	{
		UE_LOG(LogMVPlayerDodge, Warning, TEXT("Dodge naming fallback failed because TableManager is not available."));
		return false;
	}

	const UDataTable* ActionDataTable = TableManager
		? TableManager->FindDataTable(ActionTableName)
		: nullptr;
	if (!ActionDataTable)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("Dodge naming fallback failed because table was not found. CharacterIndexCode=%s Table=%s."),
			*CharacterIndexCode.ToString(),
			*ActionTableName.ToString());
		return false;
	}

	OutActionRowHandle.ActionRow.DataTable = const_cast<UDataTable*>(ActionDataTable);
	OutActionRowHandle.ActionRow.RowName = MakeDodgeActionRowName(*OwnerCharacter, DodgeInput, DefaultDodgeRowIndex);
	return IsDodgeActionRowAvailable(OutActionRowHandle)
		|| TryResolveBareHandDodgeActionRowHandle(DodgeInput, OutActionRowHandle);
}

bool UMVPlayerDodge::TryResolveStanceDodgeActionRowHandle(
	const FMVDodgeInputContext& DodgeInput,
	FMVDodgeActionRowHandle& OutActionRowHandle) const
{
	const AMVPlayerCharacter* OwnerCharacter = GetPlayerCharacter();
	const UMVLocomotionStanceData* Stance = OwnerCharacter ? OwnerCharacter->GetLocomotionStance() : nullptr;
	if (!Stance || OwnerCharacter->GetCharacterIsLying())
	{
		return false;
	}

	const FMVDodgeActionRowHandle* Slot = Stance->Dodge.FindSlot(
		DodgeInput.bHasMovementInput,
		DodgeInput.bUsesStep,
		DodgeInput.RowDirection);
	if (!Slot || !IsDodgeActionRowAvailable(*Slot))
	{
		return false;
	}

	OutActionRowHandle = *Slot;
	return true;
}

bool UMVPlayerDodge::TryResolveBareHandDodgeActionRowHandle(
	const FMVDodgeInputContext& DodgeInput,
	FMVDodgeActionRowHandle& InOutActionRowHandle) const
{
	// Ïä§ÌÉ†Ïä§ Ïä¨Î°Ø¬∑Ïä§ÌÉÄÏùº ÌñâÏù¥ Î™®Îëê ÏóÜÎäî Ïû•ÎπÑ(Mage¬∑Hammer¬∑GreatSword Îì±)Îäî Í∞ôÏùÄ ÌÖåÏù¥Î∏îÏùò Îß®ÏÜê Ìñâ ÏÇ¨Ïö©
	const AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	if (!OwnerCharacter || !InOutActionRowHandle.ActionRow.DataTable)
	{
		return false;
	}

	InOutActionRowHandle.ActionRow.RowName = MakeDodgeActionRowName(
		*OwnerCharacter,
		DodgeInput,
		DefaultDodgeRowIndex,
		EMVEquippedStyle::BareHand);
	InOutActionRowHandle.StartSection = NAME_None;
	return IsDodgeActionRowAvailable(InOutActionRowHandle);
}

bool UMVPlayerDodge::IsDodgeActionRowAvailable(const FMVDodgeActionRowHandle& ActionRowHandle)
{
	return ActionRowHandle.IsValid()
		&& ActionRowHandle.ActionRow.DataTable->FindRowUnchecked(ActionRowHandle.ActionRow.RowName) != nullptr;
}

bool UMVPlayerDodge::EvaluateDodgeChooserActionRowHandle(
	const FMVDodgeInputContext& DodgeInput,
	FMVDodgeActionRowHandle& OutActionRowHandle)
{
	OutActionRowHandle.Reset();
	ChooserDodgeActionRowHandle.Reset();

	if (!DodgeChooserTable.IsValid())
	{
		UE_LOG(LogMVPlayerDodge, Warning, TEXT("Dodge chooser path is invalid."));
		return false;
	}

	UChooserTable* ChooserTable = Cast<UChooserTable>(DodgeChooserTable.TryLoad());
	if (!ChooserTable)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("Dodge chooser failed to load. Path=%s."),
			*DodgeChooserTable.ToString());
		return false;
	}

	AMVPlayerCharacter* OwnerCharacter = GetPlayerCharacter();
	FChooserEvaluationContext Context;
	if (OwnerCharacter)
	{
		Context.AddObjectParam(OwnerCharacter);
	}
	else
	{
		return false;
	}
	Context.AddStructParam(ChooserDodgeActionRowHandle);

	TSoftObjectPtr<UObject> SelectedObject;
	UChooserTable::EvaluateChooser(
		Context,
		ChooserTable,
		FObjectChooserBase::FObjectChooserSoftObjectIteratorCallback::CreateLambda(
			[&SelectedObject](const TSoftObjectPtr<UObject>& InResult)
			{
				SelectedObject = InResult;
				return FObjectChooserBase::EIteratorStatus::Stop;
			}));

	if (ChooserDodgeActionRowHandle.IsValid())
	{
		OutActionRowHandle = ChooserDodgeActionRowHandle;
		// ¥©øÓ ªÛ≈¬¿« ≈ª√‚ »∏««¥¬ πÊ«‚ ¿‘∑¬¿Ã æ¯æÓµµ Chooser∞° ∞Ì∏• ≈ª√‚ «‡¿ª ±◊¥Î∑Œ æ¥¥Ÿ
		if (!DodgeInput.bHasMovementInput && !OwnerCharacter->GetCharacterIsLying())
		{
			OutActionRowHandle.ActionRow.RowName = MakeDodgeActionRowName(*OwnerCharacter, DodgeInput, DefaultDodgeRowIndex);
			OutActionRowHandle.StartSection = NAME_None;
		}

		// ¥©øˆ¿÷¥¬ ªÛ≈¬ø°º≠ ±∏∏£±‚ Ω√, ƒ≥∏Ø≈Õ ¿Ãµø Active && ƒ≥∏Ø≈Õ bIsLying¿ª false
		OwnerCharacter->SetCharacterMovementRotationActive(true, true);
		OwnerCharacter->SetCharacterIsLying(false);

		return true;
	}

	UObject* ResolvedObject = SelectedObject.IsValid()
		? SelectedObject.Get()
		: SelectedObject.LoadSynchronous();
	UDataTable* SelectedDataTable = Cast<UDataTable>(ResolvedObject);
	if (!SelectedDataTable)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("Dodge chooser did not return FMVDodgeActionRowHandle or UDataTable fallback. SelectedObject=%s."),
			*GetNameSafe(ResolvedObject));
		return false;
	}

	OutActionRowHandle.ActionRow.DataTable = SelectedDataTable;
	OutActionRowHandle.ActionRow.RowName = MakeDodgeActionRowName(*OwnerCharacter, DodgeInput, DefaultDodgeRowIndex);
	OutActionRowHandle.StartSection = NAME_None;
	return OutActionRowHandle.IsValid();
}

FName UMVPlayerDodge::MakeDodgeActionTableName(const FGameplayTag CharacterIndexCode) const
{
	const FString CharacterIndexCodeToken = DodgeCharacterIndexCodeToTableToken(CharacterIndexCode);
	return CharacterIndexCodeToken.IsEmpty()
		? NAME_None
		: FName(*FString::Printf(TEXT("Dodge_%s"), *CharacterIndexCodeToken));
}

FName UMVPlayerDodge::MakeDodgeActionTableName(const UDataTable* ActionDataTable) const
{
	if (!ActionDataTable)
	{
		return NAME_None;
	}

	FString TableName = ActionDataTable->GetName();
	TableName.RemoveFromStart(TEXT("DT_"));
	return FName(*TableName);
}

FName UMVPlayerDodge::MakeDodgeActionRowName(
	const AMVCharacterBase& OwnerCharacter,
	const FMVDodgeInputContext& DodgeInput,
	const int32 Index,
	const EMVEquippedStyle StyleOverride) const
{
	const FString CharacterIndexCodeToken = DodgeCharacterIndexCodeToTableToken(OwnerCharacter.GetCharacterIndexCode());
	if (CharacterIndexCodeToken.IsEmpty())
	{
		return NAME_None;
	}

	const FString EquippedStyleToken = DodgeEquippedStyleToRowToken(
		StyleOverride != EMVEquippedStyle::None ? StyleOverride : OwnerCharacter.GetEquippedStyle());
	
	if (EquippedStyleToken.IsEmpty())
	{
		return NAME_None;
	}
	
	const int32 ClampedIndex = FMath::Max(1, Index);
	if (!DodgeInput.bHasMovementInput)
	{
		return FName(*FString::Printf(
			TEXT("Dodge_%s_Backstep_%s_%02d"),
			*CharacterIndexCodeToken,
			*EquippedStyleToken,
			ClampedIndex));
	}

	if (DodgeInput.bUsesStep)
	{
		const FString DirectionToken = DodgeDirectionToRowToken(DodgeInput.RowDirection);
		return FName(*FString::Printf(
			TEXT("Dodge_%s_Step_%s_%s_%02d"),
			*CharacterIndexCodeToken,
			*EquippedStyleToken,
			*DirectionToken,
			ClampedIndex));
	}

	return FName(*FString::Printf(
		TEXT("Dodge_%s_Roll_%s_%02d"),
		*CharacterIndexCodeToken,
		*EquippedStyleToken,
		ClampedIndex));
}

FGameplayTag UMVPlayerDodge::ResolveCharacterIndexCode() const
{
	const AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	return OwnerCharacter ? OwnerCharacter->GetCharacterIndexCode() : FGameplayTag();
}

bool UMVPlayerDodge::CanTransitionCurrentAction(const UMVInputManagerComponent& InputManager, const UMVActionComponent& ActionComponent) const
{
	return InputManager.IsRecoveryEscapeWindowOpen()
		&& ActionComponent.CanInterruptActiveAction();
}

const FMVDodgeActionRow* UMVPlayerDodge::FindDodgeActionRow(
	const FDataTableRowHandle ActionRowHandle) const
{
	if (!ActionRowHandle.DataTable || ActionRowHandle.RowName.IsNone())
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("FindDodgeActionRow failed because row handle is invalid. DataTable=%s Row=%s."),
			*GetNameSafe(ActionRowHandle.DataTable),
			*ActionRowHandle.RowName.ToString());
		return nullptr;
	}

	if (!ActionRowHandle.DataTable->GetRowStruct()
		|| !ActionRowHandle.DataTable->GetRowStruct()->IsChildOf(FMVDodgeActionRow::StaticStruct()))
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("FindDodgeActionRow failed because table row struct is invalid. DataTable=%s RowStruct=%s Expected=MVDodgeActionRow."),
			*GetNameSafe(ActionRowHandle.DataTable),
			ActionRowHandle.DataTable->GetRowStruct() ? *ActionRowHandle.DataTable->GetRowStruct()->GetName() : TEXT("None"));
		return nullptr;
	}

	const FMVDodgeActionRow* DodgeActionRow = ActionRowHandle.DataTable->FindRow<FMVDodgeActionRow>(
		ActionRowHandle.RowName,
		TEXT("MVPlayerDodge"),
		false);
	if (!DodgeActionRow)
	{
		UE_LOG(
			LogMVPlayerDodge,
			Warning,
			TEXT("FindDodgeActionRow failed because row was not found. DataTable=%s Row=%s AvailableRows=%s."),
			*GetNameSafe(ActionRowHandle.DataTable),
			*ActionRowHandle.RowName.ToString(),
			*MVDodgeBuildAvailableRowNameLog(*ActionRowHandle.DataTable));
		return nullptr;
	}

	if (!DodgeActionRow->bEnabled)
	{
		return nullptr;
	}

	return DodgeActionRow;
}

bool UMVPlayerDodge::CanConsumeDodgeCost(
	const FMVDodgeActionRow& DodgeActionRow,
	float& OutInstantCost) const
{
	OutInstantCost = 0.0f;

	const AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	const UMVStatComponent* StatComponent = OwnerCharacter
		? OwnerCharacter->FindComponentByClass<UMVStatComponent>()
		: nullptr;
	if (!StatComponent)
	{
		return true;
	}

	if (StatComponent->IsStaminaExhausted())
	{
		return false;
	}

	if (DodgeActionRow.StaminaCostType == EMVActionResourceCostType::Instant)
	{
		OutInstantCost = FMath::Max(0.0f, DodgeActionRow.StaminaCost)
			* StatComponent->GetDodgeStaminaCostMultiplier();
	}

	// ∞¯∞›°§Ω∫≈≥∞˙ ∞∞¿∫ ±‚¡ÿ: ∫ÒøÎ ¿¸∑Æ¿Ã æ¯æÓµµ ≥≤¿∫ Ω∫≈¬πÃ≥ ∞° ¿÷¿∏∏È Ω√¿€«œ∞Ì ≥≤¿∫ ∏∏≈≠ º“¡¯
	return OutInstantCost <= 0.0f || StatComponent->HasAnyStamina();
}

bool UMVPlayerDodge::ConsumeDodgeCost(float InstantCost)
{
	AMVCharacterBase* OwnerCharacter = GetPlayerCharacter();
	UMVStatComponent* StatComponent = OwnerCharacter
		? OwnerCharacter->FindComponentByClass<UMVStatComponent>()
		: nullptr;
	if (!StatComponent || InstantCost <= 0.0f)
	{
		return true;
	}

	return StatComponent->ConsumeStaminaAllowPartial(InstantCost);
}

void UMVPlayerDodge::ApplyDodgeChooserSnapshot(
	AMVCharacterBase& OwnerCharacter,
	const bool bHasMovementInput,
	const ELocomotionDirection InputDirection,
	const FVector& MovementDirection) const
{
	OwnerCharacter.bHasDodgeMovementInput = bHasMovementInput;

	if (!bHasMovementInput)
	{
		OwnerCharacter.ApplyLocomotionDirectionSnapshot(-OwnerCharacter.GetActorForwardVector());
		OwnerCharacter.LocomotionDirection = ELocomotionDirection::B;
		OwnerCharacter.LocomotionDirectionFromAcceleration = ELocomotionDirection::B;
		return;
	}

	if (!MovementDirection.IsNearlyZero())
	{
		OwnerCharacter.ApplyLocomotionDirectionSnapshot(MovementDirection);
	}

	OwnerCharacter.LocomotionDirection = InputDirection;
	OwnerCharacter.LocomotionDirectionFromAcceleration = InputDirection;
}

bool UMVPlayerDodge::TryHandleActionInput(
	const FGameplayTag ActionInputTag,
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput)
{
	if (!ActionInputTag.MatchesTagExact(MVGameplayTags::Action_Input_Dodge))
	{
		return false;
	}

	if (bHasMovementInput)
	{
		CacheControllerSpaceMovementInput(ControllerSpaceInput);
	}

	return TryStartDodgeAction(MakeDodgeInputContext(ControllerSpaceInput, bHasMovementInput));
}

bool UMVPlayerDodge::TryConsumeDodgeMotion(
	const FVector2D ControllerSpaceInput,
	const bool bHasMovementInput,
	FMVDodgeMotion& OutMotion)
{
	OutMotion = FMVDodgeMotion();
	AMVPlayerCharacter* OwnerCharacter = GetPlayerCharacter();
	if (!OwnerCharacter || OwnerCharacter->GetCharacterIsLying())
	{
		return false;
	}

	if (bHasMovementInput)
	{
		CacheControllerSpaceMovementInput(ControllerSpaceInput);
	}

	const FMVDodgeInputContext DodgeInput = MakeDodgeInputContext(ControllerSpaceInput, bHasMovementInput);
	// ÌöåÏ†ÑÏùÄ Í±¥ÎìúÎ¶¨ÏßÄ ÏïäÍ≥† chooser Î¨∏Îß•Îßå ÏùºÎ∞ò ÌöåÌîºÏôÄ Í∞ôÍ≤å ÎßûÏ∂òÎã§.
	ApplyDodgeChooserSnapshot(
		*OwnerCharacter,
		DodgeInput.bHasMovementInput,
		DodgeInput.RowDirection,
		DodgeInput.MovementDirection);
	CachedControllerSpaceMovementInput = FVector2D::ZeroVector;
	CachedControllerSpaceMovementInputFrame = 0;

	FMVDodgeActionRowHandle ActionRowHandle;
	if (!ResolveDodgeActionRowHandle(DodgeInput, ActionRowHandle))
	{
		return false;
	}

	const FMVDodgeActionRow* DodgeActionRow = FindDodgeActionRow(ActionRowHandle.ActionRow);
	const UAnimMontage* Montage = DodgeActionRow ? Cast<UAnimMontage>(DodgeActionRow->Montage.TryLoad()) : nullptr;
	if (!Montage)
	{
		return false;
	}

	float InstantCost = 0.0f;
	if (!CanConsumeDodgeCost(*DodgeActionRow, InstantCost))
	{
		return false;
	}

	// ÌöåÌîº Î™ΩÌÉÄÏ£ºÏùò Invincible ÎÖ∏Ìã∞ÌååÏù¥ Íµ¨Í∞ÑÏùÑ ÏãúÏûë ÏÑπÏÖò Í∏∞Ï§Ä ÏãúÍ∞ÑÏúºÎ°ú ÏòÆÍ∏¥Îã§.
	float RangeStart = 0.0f;
	float RangeEnd = Montage->GetPlayLength();
	const FName StartSection = ActionRowHandle.StartSection.IsNone()
		? DodgeActionRow->DefaultStartSection
		: ActionRowHandle.StartSection;
	const int32 SectionIndex = StartSection.IsNone() ? INDEX_NONE : Montage->GetSectionIndex(StartSection);
	if (SectionIndex != INDEX_NONE)
	{
		Montage->GetSectionStartAndEndTime(SectionIndex, RangeStart, RangeEnd);
	}

	const float PlayRate = DodgeActionRow->PlayRate > 0.0f ? DodgeActionRow->PlayRate : 1.0f;
	for (const FAnimNotifyEvent& Event : Montage->Notifies)
	{
		if (!Event.NotifyStateClass || !Event.NotifyStateClass->IsA<UMVAnimNotifyState_Invincible>())
		{
			continue;
		}

		const float Begin = FMath::Max(0.0f, (FMath::Max(Event.GetTriggerTime(), RangeStart) - RangeStart) / PlayRate);
		const float End = (FMath::Min(Event.GetEndTriggerTime(), RangeEnd) - RangeStart) / PlayRate;
		if (End <= Begin)
		{
			continue;
		}
		OutMotion.InvincibleStart = OutMotion.HasInvincibility() ? FMath::Min(OutMotion.InvincibleStart, Begin) : Begin;
		OutMotion.InvincibleEnd = FMath::Max(OutMotion.InvincibleEnd, End);
	}

	OutMotion.Direction = DodgeInput.bHasMovementInput
		? DodgeInput.MovementDirection.GetSafeNormal2D()
		: -OwnerCharacter->GetActorForwardVector().GetSafeNormal2D();
	if (OutMotion.Direction.IsNearlyZero() || !ConsumeDodgeCost(InstantCost))
	{
		OutMotion = FMVDodgeMotion();
		return false;
	}

	return true;
}

void UMVPlayerDodge::HandleActionEnded(
	const FName ActionTableName,
	const FName ActionRowName,
	const bool)
{
	const bool bEndedActiveDodgeAction = !ActiveDodgeActionTableName.IsNone()
		&& !ActiveDodgeActionRowName.IsNone()
		&& ActionTableName == ActiveDodgeActionTableName
		&& ActionRowName == ActiveDodgeActionRowName;
	if (!bEndedActiveDodgeAction)
	{
		return;
	}

	ActiveDodgeActionTableName = NAME_None;
	ActiveDodgeActionRowName = NAME_None;
	EndLockOnPawnRotationSuppressionForDodge();
}
