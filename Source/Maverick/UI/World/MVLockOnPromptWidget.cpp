#include "UI/World/MVLockOnPromptWidget.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/CanvasPanelSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Image.h"
#include "Components/MVStatComponent.h"
#include "Components/SizeBox.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "LockOnTargetComponent.h"
#include "TargetComponent.h"
#include "TargetHandlers/TargetHandlerBase.h"
#include "Styling/CoreStyle.h"

UMVLockOnPromptWidget::UMVLockOnPromptWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoFadeInOnConstruct = false;
}

void UMVLockOnPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	USizeBox* Box = WidgetTree->ConstructWidget<USizeBox>();
	Box->SetWidthOverride(36.0f);
	Box->SetHeightOverride(36.0f);
	PromptBadge = WidgetTree->ConstructWidget<UOverlay>();
	PromptBadge->SetVisibility(ESlateVisibility::Hidden);
	PromptBadge->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

	PromptFrame = WidgetTree->ConstructWidget<UImage>();
	UOverlaySlot* FrameSlot = PromptBadge->AddChildToOverlay(PromptFrame);
	FrameSlot->SetHorizontalAlignment(HAlign_Fill);
	FrameSlot->SetVerticalAlignment(VAlign_Fill);

	PromptLabel = WidgetTree->ConstructWidget<UTextBlock>();
	PromptLabel->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 13));
	UOverlaySlot* LabelSlot = PromptBadge->AddChildToOverlay(PromptLabel);
	LabelSlot->SetHorizontalAlignment(HAlign_Center);
	LabelSlot->SetVerticalAlignment(VAlign_Center);

	SetPromptStyle(false);
	Box->AddChild(PromptBadge);
	WidgetTree->RootWidget = Box;
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UMVLockOnPromptWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UWorld* World = GetWorld(); World && World->IsGameWorld())
	{
		World->GetTimerManager().SetTimer(PreviewSearchTimer, this, &ThisClass::RefreshPreviewTarget, 0.1f, true);
	}
}

void UMVLockOnPromptWidget::NativeDestruct()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(PreviewSearchTimer);
	}
	HidePrompt();

	Super::NativeDestruct();
}

void UMVLockOnPromptWidget::RefreshPreviewTarget()
{
	const APawn* Pawn = GetOwningPlayerPawn();
	const ULockOnTargetComponent* LockOn = Pawn && Pawn->IsLocallyControlled()
		? Pawn->FindComponentByClass<ULockOnTargetComponent>() : nullptr;
	UTargetHandlerBase* Handler = LockOn ? LockOn->GetTargetHandler() : nullptr;
	if (!Handler || !Handler->GetWorld() || !LockOn->CanCaptureTarget() || LockOn->IsTargetLocked())
	{
		HidePrompt();
		return;
	}

	const FTargetInfo Candidate = Handler->FindTarget().Target;
	AActor* NextTarget = Handler->IsTargetValid(Candidate.TargetComponent)
		? Candidate.TargetComponent->GetOwner() : nullptr;
	if (PreviewTarget.Get() != NextTarget)
	{
		PreviewTarget = NextTarget;
		PulseElapsed = 0.0f;
	}
}

void UMVLockOnPromptWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	UCanvasPanelSlot* PromptSlot = Cast<UCanvasPanelSlot>(Slot);
	const APawn* Pawn = GetOwningPlayerPawn();
	const ULockOnTargetComponent* LockOn = Pawn && Pawn->IsLocallyControlled()
		? Pawn->FindComponentByClass<ULockOnTargetComponent>() : nullptr;
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const ECommonInputType InputType = Input ? Input->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	if (!PromptBadge || !PromptSlot || !LockOn || LockOn->IsTargetLocked() || !LockOn->CanCaptureTarget()
		|| InputType == ECommonInputType::Touch)
	{
		HidePrompt();
		return;
	}

	const AActor* Target = PreviewTarget.Get();
	const UMVStatComponent* Stat = Target ? Target->FindComponentByClass<UMVStatComponent>() : nullptr;
	if (!Target || (Stat && Stat->IsDead()))
	{
		PromptBadge->SetVisibility(ESlateVisibility::Hidden);
		return;
	}

	const FVector AboveHead = GetOverheadAnchor(*Target);
	FVector2D Position;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(GetOwningPlayer(), AboveHead, Position, true))
	{
		PromptBadge->SetVisibility(ESlateVisibility::Hidden);
		return;
	}

	const bool bGamepad = InputType == ECommonInputType::Gamepad;
	if (bShowingGamepad != bGamepad)
	{
		SetPromptStyle(bGamepad);
	}

	constexpr float PulsePeriod = 1.35f;
	const float Pulse = 0.5f + 0.5f * FMath::Cos(2.0f * UE_PI * PulseElapsed / PulsePeriod);
	PulseElapsed = FMath::Fmod(PulseElapsed + InDeltaTime, PulsePeriod);
	PromptSlot->SetPosition(Position);
	const double Scale = FMath::Lerp(0.87, 1.07, static_cast<double>(Pulse));
	PromptBadge->SetRenderScale(FVector2D(Scale, Scale));
	PromptBadge->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UMVLockOnPromptWidget::SetPromptStyle(bool bGamepad)
{
	bShowingGamepad = bGamepad;
	PromptLabel->SetText(FText::FromString(bGamepad ? TEXT("R3") : TEXT("Q")));
	PromptFrame->SetBrush(FSlateRoundedBoxBrush(
		FLinearColor(0.025f, 0.022f, 0.018f, 0.88f),
		bGamepad ? 18.0f : 2.0f,
		FLinearColor(0.92f, 0.89f, 0.82f, 0.9f),
		0.85f,
		FVector2D(36.0f, 36.0f)));
}

void UMVLockOnPromptWidget::HidePrompt()
{
	PreviewTarget.Reset();
	PulseElapsed = 0.0f;
	if (PromptBadge)
	{
		PromptBadge->SetVisibility(ESlateVisibility::Hidden);
	}
}
