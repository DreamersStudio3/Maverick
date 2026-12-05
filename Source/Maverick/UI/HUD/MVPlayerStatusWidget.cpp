#include "UI/HUD/MVPlayerStatusWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/MVStatComponent.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "GameFramework/Pawn.h"
#include "UI/HUD/MVStatusBarWidget.h"

void UMVPlayerStatusWidget::BindToStatComponent(UMVStatComponent* InStatComponent)
{
	if (BoundStatComponent == InStatComponent)
	{
		return;
	}

	UnbindStatComponent();
	BoundStatComponent = InStatComponent;

	if (!BoundStatComponent)
	{
		return;
	}

	BoundStatComponent->OnHPChanged.AddUniqueDynamic(this, &UMVPlayerStatusWidget::HandleHPChanged);
	BoundStatComponent->OnStaminaChanged.AddUniqueDynamic(this, &UMVPlayerStatusWidget::HandleStaminaChanged);
	BoundStatComponent->OnMPChanged.AddUniqueDynamic(this, &UMVPlayerStatusWidget::HandleMPChanged);
	BoundStatComponent->OnStatRecentLossHoldChanged.AddUniqueDynamic(
		this,
		&UMVPlayerStatusWidget::HandleStatRecentLossHoldChanged);

	HandleHPChanged(BoundStatComponent->CurrentHP, BoundStatComponent->MaxHP);
	HandleStaminaChanged(BoundStatComponent->CurrentStamina, BoundStatComponent->MaxStamina);
	HandleMPChanged(BoundStatComponent->CurrentMP, BoundStatComponent->MaxMP);
	HandleStatRecentLossHoldChanged(BoundStatComponent->IsRecoverableStatRecoveryPaused());
}

void UMVPlayerStatusWidget::UnbindStatComponent()
{
	if (!BoundStatComponent)
	{
		return;
	}

	BoundStatComponent->OnHPChanged.RemoveDynamic(this, &UMVPlayerStatusWidget::HandleHPChanged);
	BoundStatComponent->OnStaminaChanged.RemoveDynamic(this, &UMVPlayerStatusWidget::HandleStaminaChanged);
	BoundStatComponent->OnMPChanged.RemoveDynamic(this, &UMVPlayerStatusWidget::HandleMPChanged);
	BoundStatComponent->OnStatRecentLossHoldChanged.RemoveDynamic(
		this,
		&UMVPlayerStatusWidget::HandleStatRecentLossHoldChanged);
	HandleStatRecentLossHoldChanged(false);
	BoundStatComponent = nullptr;
}

void UMVPlayerStatusWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	BuildNativeWidgetTree();
	ConfigureStatusBars();
	BuildHealingPotionGauge();
}

void UMVPlayerStatusWidget::NativeConstruct()
{
	Super::NativeConstruct();

	ConfigureStatusBars();

	APawn* OwningPawn = GetOwningPlayerPawn();
	BindToStatComponent(OwningPawn ? OwningPawn->FindComponentByClass<UMVStatComponent>() : nullptr);
}

void UMVPlayerStatusWidget::NativeDestruct()
{
	UnbindStatComponent();
	Super::NativeDestruct();
}

void UMVPlayerStatusWidget::BuildNativeWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UVerticalBox* RootBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PlayerStatusRoot"));
	HPBar = WidgetTree->ConstructWidget<UMVStatusBarWidget>(UMVStatusBarWidget::StaticClass(), TEXT("HPBar"));
	StaminaBar = WidgetTree->ConstructWidget<UMVStatusBarWidget>(UMVStatusBarWidget::StaticClass(), TEXT("StaminaBar"));
	MPBar = WidgetTree->ConstructWidget<UMVStatusBarWidget>(UMVStatusBarWidget::StaticClass(), TEXT("MPBar"));

	WidgetTree->RootWidget = RootBox;

	if (UVerticalBoxSlot* HPSlot = RootBox->AddChildToVerticalBox(HPBar))
	{
		FSlateChildSize SlotSize;
		SlotSize.SizeRule = ESlateSizeRule::Fill;
		SlotSize.Value = 1.5f;
		HPSlot->SetSize(SlotSize);
		HPSlot->SetHorizontalAlignment(HAlign_Fill);
		HPSlot->SetVerticalAlignment(VAlign_Fill);
	}

	if (UVerticalBoxSlot* MPSlot = RootBox->AddChildToVerticalBox(MPBar))
	{
		FSlateChildSize SlotSize;
		SlotSize.SizeRule = ESlateSizeRule::Fill;
		SlotSize.Value = 1.0f;
		MPSlot->SetSize(SlotSize);
		MPSlot->SetHorizontalAlignment(HAlign_Fill);
		MPSlot->SetVerticalAlignment(VAlign_Fill);
	}

	if (UVerticalBoxSlot* StaminaSlot = RootBox->AddChildToVerticalBox(StaminaBar))
	{
		FSlateChildSize SlotSize;
		SlotSize.SizeRule = ESlateSizeRule::Fill;
		SlotSize.Value = 1.0f;
		StaminaSlot->SetSize(SlotSize);
		StaminaSlot->SetHorizontalAlignment(HAlign_Fill);
		StaminaSlot->SetVerticalAlignment(VAlign_Fill);
	}
}

void UMVPlayerStatusWidget::BuildHealingPotionGauge()
{
	UVerticalBox* StatusRows = WidgetTree ? Cast<UVerticalBox>(WidgetTree->RootWidget) : nullptr;
	if (!StatusRows)
	{
		return;
	}

	UHorizontalBox* Gauge = WidgetTree->ConstructWidget<UHorizontalBox>();
	UVerticalBoxSlot* GaugeSlot = StatusRows->AddChildToVerticalBox(Gauge);
	GaugeSlot->SetHorizontalAlignment(HAlign_Left);
	GaugeSlot->SetPadding(FMargin(0.0f, 4.0f, 0.0f, 0.0f));
	Gauge->SetVisibility(ESlateVisibility::HitTestInvisible);

	constexpr int32 HealingPotionSegmentCount = 3;
	for (int32 Index = 0; Index < HealingPotionSegmentCount; ++Index)
	{
		USizeBox* SegmentSize = WidgetTree->ConstructWidget<USizeBox>();
		SegmentSize->SetWidthOverride(24.0f);
		SegmentSize->SetHeightOverride(7.0f);
		UBorder* Segment = WidgetTree->ConstructWidget<UBorder>();
		SegmentSize->AddChild(Segment);
		Gauge->AddChildToHorizontalBox(SegmentSize)->SetPadding(FMargin(0.0f, 0.0f, 3.0f, 0.0f));
		HealingPotionSegments.Add(Segment);
	}
	SetHealingPotionCharges(0);
}

void UMVPlayerStatusWidget::SetHealingPotionCharges(int32 Count)
{
	for (int32 Index = 0; Index < HealingPotionSegments.Num(); ++Index)
	{
		HealingPotionSegments[Index]->SetBrushColor(Index < Count
			? FLinearColor(0.94f, 0.55f, 0.22f, 1.0f)
			: FLinearColor(0.06f, 0.04f, 0.03f, 0.85f));
	}
}

void UMVPlayerStatusWidget::ConfigureStatusBars()
{
	if (HPBar)
	{
		HPBar->SetFillColor(FLinearColor(0.82f, 0.08f, 0.08f, 1.0f));
		ApplyStatusBarSize(HPBar, StatusBarReferenceMaxValue, HPBaseBarWidth, HPMaxBarWidth, HPWidthPerMaxPoint, HPBarHeight);
		HPBar->SetLabelVisible(false);
		HPBar->SetValueVisible(false);
	}

	if (StaminaBar)
	{
		StaminaBar->SetFillColor(FLinearColor(0.08f, 0.62f, 0.22f, 1.0f));
		ApplyStatusBarSize(StaminaBar, StatusBarReferenceMaxValue, StaminaBaseBarWidth, StaminaMaxBarWidth, StaminaWidthPerMaxPoint, StaminaBarHeight);
		StaminaBar->SetLabelVisible(false);
		StaminaBar->SetValueVisible(false);
	}

	if (MPBar)
	{
		MPBar->SetFillColor(FLinearColor(0.13f, 0.32f, 0.88f, 1.0f));
		ApplyStatusBarSize(MPBar, StatusBarReferenceMaxValue, MPBaseBarWidth, MPMaxBarWidth, MPWidthPerMaxPoint, MPBarHeight);
		MPBar->SetLabelVisible(false);
		MPBar->SetValueVisible(false);
	}
}

void UMVPlayerStatusWidget::ApplyStatusBarSize(
	UMVStatusBarWidget* StatusBar,
	float MaxValue,
	float BaseWidth,
	float MaxWidth,
	float WidthPerMaxPoint,
	float Height) const
{
	if (!StatusBar)
	{
		return;
	}

	const float ExtraMaxValue = FMath::Max(0.0f, MaxValue - StatusBarReferenceMaxValue);
	const float TargetWidth = FMath::Clamp(BaseWidth + ExtraMaxValue * WidthPerMaxPoint, 0.0f, MaxWidth);
	StatusBar->SetBarSize(TargetWidth, Height);
}

void UMVPlayerStatusWidget::HandleHPChanged(float CurrentValue, float MaxValue)
{
	if (HPBar)
	{
		ApplyStatusBarSize(HPBar, MaxValue, HPBaseBarWidth, HPMaxBarWidth, HPWidthPerMaxPoint, HPBarHeight);
		HPBar->SetProgress(CurrentValue, MaxValue);
	}
}

void UMVPlayerStatusWidget::HandleStaminaChanged(float CurrentValue, float MaxValue)
{
	if (StaminaBar)
	{
		// 스태미나 무제한이면 제약이 없으므로 바를 숨긴다
		const bool bUnlimited = BoundStatComponent && BoundStatComponent->bUnlimitedStamina;
		StaminaBar->SetVisibility(bUnlimited ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		ApplyStatusBarSize(StaminaBar, MaxValue, StaminaBaseBarWidth, StaminaMaxBarWidth, StaminaWidthPerMaxPoint, StaminaBarHeight);
		StaminaBar->SetProgress(CurrentValue, MaxValue);
	}
}

void UMVPlayerStatusWidget::HandleMPChanged(float CurrentValue, float MaxValue)
{
	if (MPBar)
	{
		ApplyStatusBarSize(MPBar, MaxValue, MPBaseBarWidth, MPMaxBarWidth, MPWidthPerMaxPoint, MPBarHeight);
		MPBar->SetProgress(CurrentValue, MaxValue);
	}
}

void UMVPlayerStatusWidget::HandleStatRecentLossHoldChanged(bool bInHold)
{
	if (HPBar)
	{
		HPBar->SetRecentLossHoldLocked(bInHold);
	}

	if (StaminaBar)
	{
		StaminaBar->SetRecentLossHoldLocked(bInHold);
	}

	if (MPBar)
	{
		MPBar->SetRecentLossHoldLocked(bInHold);
	}
}
