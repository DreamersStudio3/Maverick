#include "UI/HUD/MVSkillSlotWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "UI/HUD/MVCooldownOverlayWidget.h"

void UMVSkillSlotWidget::SetIconStack(const TArray<UTexture2D*>& InIconStack)
{
	IconStack.Reset(InIconStack.Num());
	for (UTexture2D* Icon : InIconStack)
	{
		IconStack.Add(Icon);
	}

	ActiveStackIndex = FMath::Clamp(ActiveStackIndex, 0, FMath::Max(0, IconStack.Num() - 1));
	ApplyIcon();
}

void UMVSkillSlotWidget::SetHotKeyText(FText InHotKeyText)
{
	if (KeyGlyphRow) KeyGlyphRow->ClearChildren();
	HotKeyText = MoveTemp(InHotKeyText);
	ApplyHotKeyText();
}

void UMVSkillSlotWidget::SetHotKeyGlyphs(FText Label, const TArray<UTexture2D*>& Glyphs)
{
	SetHotKeyText(MoveTemp(Label));
	if (!KeyGlyphRow || Glyphs.IsEmpty()) return;

	for (UTexture2D* Texture : Glyphs)
	{
		if (KeyGlyphRow->HasAnyChildren())
		{
			auto* Plus = WidgetTree->ConstructWidget<UTextBlock>();
			Plus->SetText(FText::FromString(TEXT("+")));
			Plus->SetFont(HotKeyTextBlock->GetFont());
			KeyGlyphRow->AddChildToHorizontalBox(Plus)->SetVerticalAlignment(VAlign_Center);
		}
		auto* Image = WidgetTree->ConstructWidget<UImage>();
		Image->SetBrushFromTexture(Texture);
		const float Aspect = float(Texture->GetSizeX()) / FMath::Max(1, Texture->GetSizeY());
		Image->SetDesiredSizeOverride(FVector2D(24.0f * Aspect, 24.0f));
		KeyGlyphRow->AddChildToHorizontalBox(Image)->SetVerticalAlignment(VAlign_Center);
	}
	ApplyHotKeyText();
}

void UMVSkillSlotWidget::SetStatusText(FText InStatusText)
{
	StatusText = MoveTemp(InStatusText);
	if (StatusTextBlock)
	{
		StatusTextBlock->SetText(StatusText);
		StatusTextBlock->SetVisibility((StatusText.IsEmpty() || (bDiamondLayout && IconStack.IsEmpty())) ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	SetRenderOpacity((bAvailable || (bDiamondLayout && IconStack.IsEmpty())) ? 1.0f : (StatusText.IsEmpty() ? 0.42f : 0.75f));
}

void UMVSkillSlotWidget::SetSlotLabel(FText InLabel)
{
	SlotLabel = MoveTemp(InLabel);
	if (SlotLabelTextBlock) SlotLabelTextBlock->SetText(SlotLabel);
}

UTexture2D* UMVSkillSlotWidget::GetDisplayedIcon() const
{
	return IconStack.IsValidIndex(ActiveStackIndex) ? IconStack[ActiveStackIndex].Get() : nullptr;
}

void UMVSkillSlotWidget::SetRuntimeState(
	const int32 InActiveStackIndex,
	const float CooldownRemaining,
	const float CooldownDuration,
	const bool bInAvailable)
{
	const int32 PreviousStackIndex = ActiveStackIndex;
	const bool bAvailabilityChanged = bAvailable != bInAvailable;
	ActiveStackIndex = FMath::Clamp(InActiveStackIndex, 0, FMath::Max(0, IconStack.Num() - 1));
	bAvailable = bInAvailable;

	if (PreviousStackIndex != ActiveStackIndex)
	{
		ApplyIcon();
	}

	ApplyOverlayPercent(CooldownDuration > KINDA_SMALL_NUMBER
		? FMath::Clamp(CooldownRemaining / CooldownDuration, 0.0f, 1.0f)
		: 0.0f, CooldownColor);

	if (bAvailabilityChanged)
	{
		SetRenderOpacity((bAvailable || (bDiamondLayout && IconStack.IsEmpty())) ? 1.0f : (StatusText.IsEmpty() ? 0.42f : 0.75f));
	}
}

void UMVSkillSlotWidget::SetChainWindowRuntimeState(
	const int32 InActiveStackIndex,
	const float WindowRemaining,
	const float WindowDuration,
	const bool bInAvailable)
{
	SetRuntimeState(InActiveStackIndex, 0.0f, 0.0f, bInAvailable);
	ApplyOverlayPercent(WindowDuration > KINDA_SMALL_NUMBER
		? 1.0f - FMath::Clamp(WindowRemaining / WindowDuration, 0.0f, 1.0f)
		: 0.0f, ChainWindowColor);
}

void UMVSkillSlotWidget::ApplyOverlayPercent(const float Percent, const FLinearColor& Color)
{
	if (!CooldownOverlay)
	{
		return;
	}
	if (!AppliedOverlayColor.Equals(Color))
	{
		AppliedOverlayColor = Color;
		CooldownOverlay->SetOverlayColor(Color);
	}
	CooldownOverlay->SetCooldownPercent(Percent);
}

void UMVSkillSlotWidget::SetGaugeRuntimeState(
	const int32 InActiveStackIndex,
	const float GaugeRatio,
	const bool bInDisplayAvailable)
{
	const float MissingGaugeRatio = 1.0f - FMath::Clamp(GaugeRatio, 0.0f, 1.0f);

	SetRuntimeState(InActiveStackIndex, MissingGaugeRatio, 1.0f, bInDisplayAvailable);
}

void UMVSkillSlotWidget::SetSlotSize(const float InSlotSize)
{
	DesiredSlotSize = FMath::Max(1.0f, InSlotSize);
	ApplySlotSize();
}

void UMVSkillSlotWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (BuildNativeWidgetTree())
	{
		ApplyNativeFrameStyle();
	}
	EnsureStatusLabels();
	SetStatusText(StatusText);
	SetSlotLabel(SlotLabel);

	ApplySlotSize();
	ApplyIcon();
	ApplyHotKeyText();
	ApplyOverlayPercent(0.0f, CooldownColor);
}

void UMVSkillSlotWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplySlotSize();
	ApplyIcon();
	ApplyHotKeyText();
	if (CooldownOverlay)
	{
		CooldownOverlay->SetOverlayColor(AppliedOverlayColor);
	}
}

bool UMVSkillSlotWidget::BuildNativeWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return false;
	}

	SlotSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SlotSizeBox"));
	SlotFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("SlotFrame"));
	UOverlay* SlotOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SlotOverlay"));
	SkillIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("SkillIcon"));
	CooldownOverlay = WidgetTree->ConstructWidget<UMVCooldownOverlayWidget>(
		UMVCooldownOverlayWidget::StaticClass(),
		TEXT("CooldownOverlay"));
	HotKeyTextBlock = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HotKeyTextBlock"));

	WidgetTree->RootWidget = SlotSizeBox;
	SlotSizeBox->AddChild(SlotFrame);
	SlotFrame->SetPadding(FMargin(3.0f));
	SlotFrame->AddChild(SlotOverlay);

	if (UOverlaySlot* IconSlot = SlotOverlay->AddChildToOverlay(SkillIcon))
	{
		IconSlot->SetHorizontalAlignment(HAlign_Fill);
		IconSlot->SetVerticalAlignment(VAlign_Fill);
	}

	if (UOverlaySlot* CooldownSlot = SlotOverlay->AddChildToOverlay(CooldownOverlay))
	{
		CooldownSlot->SetHorizontalAlignment(HAlign_Fill);
		CooldownSlot->SetVerticalAlignment(VAlign_Fill);
	}
	CooldownOverlay->SetClipping(EWidgetClipping::ClipToBounds);

	if (UOverlaySlot* HotKeySlot = SlotOverlay->AddChildToOverlay(HotKeyTextBlock))
	{
		HotKeySlot->SetHorizontalAlignment(HAlign_Left);
		HotKeySlot->SetVerticalAlignment(VAlign_Bottom);
		HotKeySlot->SetPadding(FMargin(4.0f, 0.0f, 0.0f, 2.0f));
	}

	FSlateFontInfo HotKeyFont = HotKeyTextBlock->GetFont();
	HotKeyFont.Size = 14;
	HotKeyTextBlock->SetFont(HotKeyFont);
	HotKeyTextBlock->SetColorAndOpacity(FSlateColor(FLinearColor(0.92f, 0.95f, 1.0f, 1.0f)));
	HotKeyTextBlock->SetShadowColorAndOpacity(FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	HotKeyTextBlock->SetShadowOffset(FVector2D(1.0f, 1.0f));

	return true;
}

void UMVSkillSlotWidget::ApplyNativeFrameStyle()
{
	if (!SlotFrame)
	{
		return;
	}

	SlotFrame->SetBrush(FSlateRoundedBoxBrush(
		bDiamondLayout && IconStack.IsEmpty() ? FLinearColor(0.24f, 0.24f, 0.24f, 0.5f) : SlotBackgroundColor,
		bDiamondLayout ? 0.0f : CornerRadius,
		SlotOutlineColor,
		bDiamondLayout ? 1.0f : SlotOutlineWidth,
		FVector2D(DesiredSlotSize, DesiredSlotSize)));
}

void UMVSkillSlotWidget::ApplyIcon()
{
	if (bDiamondLayout) ApplyNativeFrameStyle();
	if (!SkillIcon)
	{
		return;
	}

	UTexture2D* ActiveIcon = IconStack.IsValidIndex(ActiveStackIndex)
		? IconStack[ActiveStackIndex].Get()
		: nullptr;
	if (ActiveIcon)
	{
		SkillIcon->SetBrushFromTexture(ActiveIcon, true);
		SkillIcon->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	else
	{
		SkillIcon->SetVisibility(ESlateVisibility::Hidden);
	}
}

void UMVSkillSlotWidget::ApplyHotKeyText()
{
	if (HotKeyTextBlock)
	{
		const bool bHasGlyphs = KeyGlyphRow && KeyGlyphRow->HasAnyChildren();
		HotKeyTextBlock->SetVisibility(bHasGlyphs ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		if (KeyGlyphRow) KeyGlyphRow->SetVisibility(bHasGlyphs ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		HotKeyTextBlock->SetText(HotKeyText);
		if (KeyLabelSizeBox) KeyLabelSizeBox->SetVisibility(HotKeyText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		HotKeyTextBlock->SetAutoWrapText(true);
		HotKeyTextBlock->SetJustification(KeyLabelSide == EMVSkillSlotKeyLabelSide::Left ? ETextJustify::Right
			: KeyLabelSide == EMVSkillSlotKeyLabelSide::Right ? ETextJustify::Left : ETextJustify::Center);
		auto Font = HotKeyTextBlock->GetFont();
		Font.Size = HotKeyText.ToString().Len() > 5 ? 10 : 14;
		HotKeyTextBlock->SetFont(Font);
		if (auto* OverlaySlot = Cast<UOverlaySlot>(HotKeyTextBlock->Slot))
		{
			OverlaySlot->SetHorizontalAlignment(HAlign_Fill);
			OverlaySlot->SetPadding(FMargin(1, 0, 1, 2));
		}
	}
}

void UMVSkillSlotWidget::EnsureStatusLabels()
{
	auto* Overlay = WidgetTree ? Cast<UOverlay>(WidgetTree->FindWidget(TEXT("SlotOverlay"))) : nullptr;
	if (!Overlay) return;
	const auto AddLabel = [this, Overlay](TObjectPtr<UTextBlock>& Target, const TCHAR* Name, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
	{
		if (Target) return;
		Target = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		auto Font = Target->GetFont();
		Font.Size = 11;
		Target->SetFont(Font);
		Target->SetColorAndOpacity(FSlateColor(FLinearColor(1, 0.9f, 0.65f, 1)));
		Target->SetShadowColorAndOpacity(FLinearColor::Black);
		Target->SetShadowOffset(FVector2D(1, 1));
		Target->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* LabelSlot = Overlay->AddChildToOverlay(Target);
		LabelSlot->SetHorizontalAlignment(Horizontal);
		LabelSlot->SetVerticalAlignment(Vertical);
		LabelSlot->SetPadding(FMargin(2));
	};
	AddLabel(StatusTextBlock, TEXT("StatusTextBlock"), HAlign_Center, VAlign_Bottom);
	AddLabel(SlotLabelTextBlock, TEXT("SlotLabelTextBlock"), HAlign_Left, VAlign_Top);
	if (StatusTextBlock)
	{
		if (auto* StatusSlot = Cast<UOverlaySlot>(StatusTextBlock->Slot)) StatusSlot->SetVerticalAlignment(VAlign_Bottom);
	}
	// 사용 키는 사각 그림 아래에 두어 상태 안내와 긴 조합 키가 겹치지 않게 한다.
	if (HotKeyTextBlock && SlotSizeBox && WidgetTree->RootWidget == SlotSizeBox)
	{
		HotKeyTextBlock->RemoveFromParent();
		auto* Column = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("SkillSlotColumn"));
		WidgetTree->RootWidget = Column;
		Column->AddChildToVerticalBox(SlotSizeBox);
		KeyLabelSizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("KeyLabelSizeBox"));
		KeyLabelSizeBox->SetHeightOverride(28);
		auto* Hints = WidgetTree->ConstructWidget<UOverlay>();
		KeyLabelSizeBox->SetContent(Hints);
		Hints->AddChildToOverlay(HotKeyTextBlock)->SetVerticalAlignment(VAlign_Center);
		KeyGlyphRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		auto* GlyphSlot = Hints->AddChildToOverlay(KeyGlyphRow);
		GlyphSlot->SetHorizontalAlignment(HAlign_Center);
		GlyphSlot->SetVerticalAlignment(VAlign_Center);
		Column->AddChildToVerticalBox(KeyLabelSizeBox);
	}
}

void UMVSkillSlotWidget::ApplySlotSize()
{
	if (SlotSizeBox)
	{
		SlotSizeBox->SetWidthOverride(DesiredSlotSize);
		SlotSizeBox->SetHeightOverride(DesiredSlotSize);
	}
	if (KeyLabelSizeBox) KeyLabelSizeBox->SetWidthOverride(DesiredSlotSize);
	if (bDiamondLayout) ApplyDiamondLayout();
}

void UMVSkillSlotWidget::SetDiamondLayout(const EMVSkillSlotKeyLabelSide InKeyLabelSide)
{
	bDiamondLayout = true;
	KeyLabelSide = InKeyLabelSide;
	if (SlotFrame)
	{
		SlotFrame->SetPadding(FMargin(1.0f));
		if (UWidget* Content = SlotFrame->GetContent()) Content->SetClipping(EWidgetClipping::ClipToBoundsAlways);
		ApplyNativeFrameStyle();
	}
	// 사용 키 열 배치는 마름모 바깥 방향 배치를 막으므로 틀과 안내를 겹침 배치로 옮긴다.
	if (WidgetTree && SlotSizeBox && KeyLabelSizeBox && Cast<UVerticalBox>(WidgetTree->RootWidget))
	{
		SlotSizeBox->RemoveFromParent();
		KeyLabelSizeBox->RemoveFromParent();
		auto* Root = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SkillSlotDiamondRoot"));
		WidgetTree->RootWidget = Root;
		for (UWidget* Child : {static_cast<UWidget*>(SlotSizeBox), static_cast<UWidget*>(KeyLabelSizeBox)})
		{
			auto* ChildSlot = Root->AddChildToOverlay(Child);
			ChildSlot->SetHorizontalAlignment(HAlign_Center);
			ChildSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	ApplySlotSize();
	ApplyHotKeyText();
}

void UMVSkillSlotWidget::ApplyDiamondLayout()
{
	// 한 변 S인 틀을 45도 돌리고, 그림·대기시간은 되돌린 뒤 √2배로 키워 마름모 전체를 덮는다.
	const float Side = DesiredSlotSize;
	const float HalfDiagonal = Side * UE_HALF_SQRT_2;
	if (SlotSizeBox)
	{
		SlotSizeBox->SetRenderTransformPivot(FVector2D(0.5f));
		SlotSizeBox->SetRenderTransformAngle(45.0f);
		SlotSizeBox->SetClipping(EWidgetClipping::ClipToBounds);
	}
	const FWidgetTransform FillTransform(FVector2D::ZeroVector, FVector2D(UE_SQRT_2), FVector2D::ZeroVector, -45.0f);
	if (SkillIcon) SkillIcon->SetRenderTransform(FillTransform);
	if (CooldownOverlay) CooldownOverlay->SetRenderTransform(FillTransform);
	if (StatusTextBlock)
	{
		StatusTextBlock->SetRenderTransformAngle(-45.0f);
		if (auto* StatusSlot = Cast<UOverlaySlot>(StatusTextBlock->Slot))
		{
			StatusSlot->SetHorizontalAlignment(HAlign_Center);
			StatusSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	if (SlotLabelTextBlock) SlotLabelTextBlock->SetVisibility(ESlateVisibility::Collapsed);
	if (!KeyLabelSizeBox)
	{
		return;
	}
	const bool bSide = KeyLabelSide == EMVSkillSlotKeyLabelSide::Left || KeyLabelSide == EMVSkillSlotKeyLabelSide::Right;
	const float LabelWidth = bSide ? SideKeyLabelWidth : Side * 1.4f;
	const float LabelHeight = 28.0f;
	KeyLabelSizeBox->SetWidthOverride(LabelWidth);
	KeyLabelSizeBox->SetHeightOverride(LabelHeight);
	constexpr float LabelGap = 4.0f;
	FVector2D Offset = FVector2D::ZeroVector;
	switch (KeyLabelSide)
	{
	case EMVSkillSlotKeyLabelSide::Above: Offset.Y = -(HalfDiagonal + LabelHeight * 0.5f + LabelGap); break;
	case EMVSkillSlotKeyLabelSide::Below: Offset.Y = HalfDiagonal + LabelHeight * 0.5f + LabelGap; break;
	case EMVSkillSlotKeyLabelSide::Left: Offset.X = -(HalfDiagonal + LabelWidth * 0.5f + LabelGap); break;
	case EMVSkillSlotKeyLabelSide::Right: Offset.X = HalfDiagonal + LabelWidth * 0.5f + LabelGap; break;
	default: break;
	}
	KeyLabelSizeBox->SetRenderTranslation(Offset);
	if (auto* GlyphSlot = KeyGlyphRow ? Cast<UOverlaySlot>(KeyGlyphRow->Slot) : nullptr)
	{
		GlyphSlot->SetHorizontalAlignment(KeyLabelSide == EMVSkillSlotKeyLabelSide::Left ? HAlign_Right :
			KeyLabelSide == EMVSkillSlotKeyLabelSide::Right ? HAlign_Left : HAlign_Center);
	}
	if (KeyLabelSide == EMVSkillSlotKeyLabelSide::Hidden) KeyLabelSizeBox->SetVisibility(ESlateVisibility::Collapsed);
}
