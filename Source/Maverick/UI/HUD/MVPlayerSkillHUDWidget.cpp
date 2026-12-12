#include "UI/HUD/MVPlayerSkillHUDWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVWeaponComponent.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "UI/HUD/MVSkillHUDPresentation.h"
#include "UI/HUD/MVSkillSlotWidget.h"
#include "Weapon/Skill/MVSkillSelectionData.h"

UMVPlayerSkillHUDWidget::UMVPlayerSkillHUDWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	FallbackSkillIcon = TSoftObjectPtr<UTexture2D>(FSoftObjectPath(TEXT("/Game/UI/Textures/SkillSelection/State/T_UI_Unknown.T_UI_Unknown")));
	const auto MakeAction = [](const TCHAR* ActionName)
	{
		return TSoftObjectPtr<UInputAction>(FSoftObjectPath(FString::Printf(TEXT("/Game/Input/Actions/IA_%s.IA_%s"), ActionName, ActionName)));
	};
	const auto AddBinding = [this, &MakeAction](EMVSkillSlot InSkillSlot, const TCHAR* ActionName, bool bModifier, const TCHAR* GamepadActionName)
	{
		auto& Binding = SkillInputBindings.AddDefaulted_GetRef();
		Binding.Slot = InSkillSlot;
		Binding.Action = MakeAction(ActionName);
		if (bModifier) Binding.Modifier = TSoftObjectPtr<UInputAction>(FSoftObjectPath(TEXT("/Game/Input/Actions/IA_SkillModifier.IA_SkillModifier")));
		if (GamepadActionName) Binding.GamepadAction = MakeAction(GamepadActionName);
	};
	AddBinding(EMVSkillSlot::QSkill, TEXT("SkillQ"), false, TEXT("GamepadSkillQTap"));
	AddBinding(EMVSkillSlot::WSkill, TEXT("SkillW"), false, TEXT("SkillW"));
	AddBinding(EMVSkillSlot::ESkill, TEXT("SkillE"), false, TEXT("SkillE"));
	AddBinding(EMVSkillSlot::RSkill, TEXT("SkillR"), false, nullptr);
	const auto AddGlyph = [this](FKey Key, const FString& Suffix)
	{
		const FString Name = TEXT("T_Prompt_") + Suffix;
		InputGlyphs.Add(Key, TSoftObjectPtr<UTexture2D>(FSoftObjectPath(
			FString::Printf(TEXT("/Game/UI/Textures/InputPrompts/%s.%s"), *Name, *Name))));
	};
	for (TCHAR Letter = 'A'; Letter <= 'Z'; ++Letter)
	{
		const FString Name = FString::Chr(Letter);
		AddGlyph(FKey(FName(*Name)), Name + TEXT("_Key_Dark"));
	}
	AddGlyph(EKeys::LeftMouseButton, TEXT("Mouse_Left_Key_Dark"));
	AddGlyph(EKeys::RightMouseButton, TEXT("Mouse_Right_Key_Dark"));
	AddGlyph(EKeys::MiddleMouseButton, TEXT("Mouse_Middle_Key_Dark"));
	AddGlyph(EKeys::LeftShift, TEXT("Shift_Key_Dark"));
	AddGlyph(EKeys::RightShift, TEXT("Shift_Key_Dark"));
	AddGlyph(EKeys::LeftControl, TEXT("Ctrl_Key_Dark"));
	AddGlyph(EKeys::RightControl, TEXT("Ctrl_Key_Dark"));
	AddGlyph(EKeys::LeftAlt, TEXT("Alt_Key_Dark"));
	AddGlyph(EKeys::RightAlt, TEXT("Alt_Key_Dark"));
	AddGlyph(EKeys::Gamepad_LeftShoulder, TEXT("PS4_L1"));
	AddGlyph(EKeys::Gamepad_LeftTrigger, TEXT("PS4_L2"));
	AddGlyph(EKeys::Gamepad_RightShoulder, TEXT("PS4_R1"));
	AddGlyph(EKeys::Gamepad_RightTrigger, TEXT("PS4_R2"));
	AddGlyph(EKeys::Gamepad_FaceButton_Top, TEXT("PS4_Triangle"));
	AddGlyph(EKeys::Gamepad_FaceButton_Left, TEXT("PS4_Square"));
	AddGlyph(EKeys::Gamepad_FaceButton_Bottom, TEXT("PS4_Cross"));
	AddGlyph(EKeys::Gamepad_FaceButton_Right, TEXT("PS4_Circle"));
}

UMVSkillSlotWidget* UMVPlayerSkillHUDWidget::GetSkillSlot(const EMVSkillSlot InSkillSlot) const
{
	switch (InSkillSlot)
	{
	case EMVSkillSlot::PassiveSkill: return PassiveSkillSlot;
	case EMVSkillSlot::QSkill: return QSkillSlot;
	case EMVSkillSlot::WSkill: return WSkillSlot;
	case EMVSkillSlot::ESkill: return ESkillSlot;
	case EMVSkillSlot::RSkill: return RSkillSlot;
	default: return nullptr;
	}
}

void UMVPlayerSkillHUDWidget::BindToCombatComponent(UMVCombatComponent* InCombatComponent)
{
	if (BoundCombatComponent.Get() == InCombatComponent)
	{
		RefreshSkillSlots();
		return;
	}
	UnbindCombatComponent();
	BoundCombatComponent = InCombatComponent;
	if (InCombatComponent) InCombatComponent->OnActivePassiveChanged.AddUniqueDynamic(this, &ThisClass::HandleActivePassiveChanged);
	if (InCombatComponent && InCombatComponent->GetOwner())
	{
		BoundWeaponComponent = InCombatComponent->GetOwner()->FindComponentByClass<UMVWeaponComponent>();
		if (auto* Weapons = BoundWeaponComponent.Get())
		{
			SelectionChangedHandle = Weapons->OnSkillSelectionChanged.AddUObject(this, &ThisClass::HandleSelectionChanged);
			Weapons->OnEquippedWeaponChanged.AddUniqueDynamic(this, &ThisClass::HandleWeaponChanged);
		}
	}
	RefreshPresentation();
	RefreshInputHints();
	RefreshSkillSlots();
}

void UMVPlayerSkillHUDWidget::UnbindCombatComponent()
{
	if (auto* Weapons = BoundWeaponComponent.Get())
	{
		Weapons->OnSkillSelectionChanged.Remove(SelectionChangedHandle);
		Weapons->OnEquippedWeaponChanged.RemoveDynamic(this, &ThisClass::HandleWeaponChanged);
	}
	if (auto* Combat = BoundCombatComponent.Get()) Combat->OnActivePassiveChanged.RemoveDynamic(this, &ThisClass::HandleActivePassiveChanged);
	SelectionChangedHandle.Reset();
	BoundWeaponComponent.Reset();
	BoundCombatComponent.Reset();
	RefreshPresentation();
	RefreshSkillSlots();
}

void UMVPlayerSkillHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildNativeWidgetTree();
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
		if (auto* Widget = GetSkillSlot(Definition.Slot)) Widget->SetSlotLabel(Definition.DisplayName);
	ApplyDiamondLayout();
	RefreshPresentation();
	RefreshInputHints();
	RefreshSkillSlots();
}

void UMVPlayerSkillHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BindInputNotifications();
	if (auto* Controller = GetOwningPlayer()) Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	APawn* Pawn = GetOwningPlayerPawn();
	BindToCombatComponent(Pawn ? Pawn->FindComponentByClass<UMVCombatComponent>() : nullptr);
}

void UMVPlayerSkillHUDWidget::NativeDestruct()
{
	if (auto* Controller = GetOwningPlayer()) Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	UnbindInputNotifications();
	UnbindCombatComponent();
	Super::NativeDestruct();
}

void UMVPlayerSkillHUDWidget::HandlePawnChanged(APawn* Previous, APawn* Next)
{
	BindToCombatComponent(Next ? Next->FindComponentByClass<UMVCombatComponent>() : nullptr);
}

void UMVPlayerSkillHUDWidget::HandleActivePassiveChanged()
{
	RefreshPresentation();
}

void UMVPlayerSkillHUDWidget::NativeTick(const FGeometry& MyGeometry, const float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// 무기 알림 뒤에도 구성이 갱신될 수 있으므로 무기 종류 변경만 가볍게 대조한다.
	if (BoundCombatComponent.IsValid() && DisplayedWeaponType != BoundCombatComponent->CurrentWeaponType) RefreshPresentation();
	RefreshSkillSlots();
}

bool UMVPlayerSkillHUDWidget::BuildNativeWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget) return false;
	SkillDiamondBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SkillDiamondBox"));
	SkillDiamondOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass(), TEXT("SkillDiamondOverlay"));
	WidgetTree->RootWidget = SkillDiamondBox;
	SkillDiamondBox->SetContent(SkillDiamondOverlay);
	// 중앙 패시브가 네 칸의 안쪽 꼭짓점을 덮도록 마지막에 추가한다.
	const TPair<TObjectPtr<UMVSkillSlotWidget>*, const TCHAR*> Slots[] = {
		{&QSkillSlot, TEXT("QSkillSlot")}, {&WSkillSlot, TEXT("WSkillSlot")}, {&RSkillSlot, TEXT("RSkillSlot")},
		{&ESkillSlot, TEXT("ESkillSlot")}, {&PassiveSkillSlot, TEXT("PassiveSkillSlot")}};
	for (const auto& [Target, Name] : Slots)
	{
		*Target = WidgetTree->ConstructWidget<UMVSkillSlotWidget>(UMVSkillSlotWidget::StaticClass(), Name);
		SkillDiamondOverlay->AddChildToOverlay(*Target);
	}
	return true;
}

void UMVPlayerSkillHUDWidget::ApplyDiamondLayout()
{
	const float HalfDiagonal = SkillSlotSize * UE_HALF_SQRT_2;
	struct FMVSkillDiamondCell { UMVSkillSlotWidget* Widget; FVector2D Direction; EMVSkillSlotKeyLabelSide LabelSide; float Scale; };
	const FMVSkillDiamondCell Cells[] = {
		{QSkillSlot, FVector2D(0, -1), EMVSkillSlotKeyLabelSide::Above, 1.0f},
		{WSkillSlot, FVector2D(1, 0), EMVSkillSlotKeyLabelSide::Right, 1.0f},
		{RSkillSlot, FVector2D(0, 1), EMVSkillSlotKeyLabelSide::Below, 1.0f},
		{ESkillSlot, FVector2D(-1, 0), EMVSkillSlotKeyLabelSide::Left, 1.0f},
		{PassiveSkillSlot, FVector2D::ZeroVector, EMVSkillSlotKeyLabelSide::Hidden, PassiveSlotScale}};
	for (const FMVSkillDiamondCell& Cell : Cells)
	{
		if (!Cell.Widget) continue;
		Cell.Widget->SetSlotSize(SkillSlotSize * Cell.Scale);
		Cell.Widget->SetDiamondLayout(Cell.LabelSide);
		Cell.Widget->SetRenderTranslation(Cell.Direction * HalfDiagonal);
		if (auto* CellSlot = Cast<UOverlaySlot>(Cell.Widget->Slot))
		{
			CellSlot->SetHorizontalAlignment(HAlign_Center);
			CellSlot->SetVerticalAlignment(VAlign_Center);
		}
	}
	if (SkillDiamondBox)
	{
		// 바깥 사용 키 안내까지 배치 공간에 포함해 HUD 정렬 기준을 시각 범위와 맞춘다.
		constexpr float SideLabelSpace = 100.0f;
		constexpr float VerticalLabelSpace = 32.0f;
		const float Extent = 2.0f * HalfDiagonal;
		SkillDiamondBox->SetWidthOverride(2.0f * (Extent + SideLabelSpace));
		SkillDiamondBox->SetHeightOverride(2.0f * (Extent + VerticalLabelSpace));
	}
}

void UMVPlayerSkillHUDWidget::HandleSelectionChanged(const FMVSkillSelectionContext& Scope)
{
	if (BoundCombatComponent.IsValid() && Scope.WeaponType == BoundCombatComponent->CurrentWeaponType
		&& GetSkillSlot(Scope.Slot)) RefreshPresentation();
}

void UMVPlayerSkillHUDWidget::HandleWeaponChanged(const FMVEquippedWeaponState& State)
{
	RefreshPresentation();
	RefreshSkillSlots();
}

void UMVPlayerSkillHUDWidget::RefreshPresentation()
{
	DisplayedWeaponType = BoundCombatComponent.IsValid() ? BoundCombatComponent->CurrentWeaponType : FGameplayTag();
	UTexture2D* Fallback = FallbackSkillIcon.LoadSynchronous();
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
	{
		auto* Widget = GetSkillSlot(Definition.Slot);
		if (!Widget) continue;
		FDataTableRowHandle Selected;
		if (BoundWeaponComponent.IsValid() && DisplayedWeaponType.IsValid())
			BoundWeaponComponent->GetEquippedSkillRow(DisplayedWeaponType, Definition.Slot, Selected);
		const auto Presentation = MVSkillHUDPresentation::Build(Selected, FallbackSkillIcon);
		TArray<UTexture2D*> Icons;
		for (const auto& Icon : Presentation.Icons)
		{
			auto* Texture = Icon.LoadSynchronous();
			Icons.Add(Texture ? Texture : Fallback);
		}
		Widget->SetIconStack(Icons);
		Widget->SetStatusText(Presentation.Status);
		Widget->SetToolTipText(FText::Format(NSLOCTEXT("SkillHUD", "Tooltip", "{0}\n{1}"), Presentation.Name, Presentation.Status));
	}
}

void UMVPlayerSkillHUDWidget::BindInputNotifications()
{
	UnbindInputNotifications();
	if (auto* Local = GetOwningLocalPlayer())
	{
		BoundInputSubsystem = Local->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
		if (auto* Input = BoundInputSubsystem.Get()) Input->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::RefreshInputHints);
		if (auto* Common = UCommonInputSubsystem::Get(Local))
			Common->OnInputMethodChangedNative.AddWeakLambda(this, [this](ECommonInputType) { RefreshInputHints(); });
	}
	RefreshInputHints();
}

void UMVPlayerSkillHUDWidget::UnbindInputNotifications()
{
	if (auto* Input = BoundInputSubsystem.Get()) Input->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::RefreshInputHints);
	BoundInputSubsystem.Reset();
	if (auto* Common = UCommonInputSubsystem::Get(GetOwningLocalPlayer())) Common->OnInputMethodChangedNative.RemoveAll(this);
}

void UMVPlayerSkillHUDWidget::RefreshInputHints()
{
	const auto* Input = BoundInputSubsystem.Get();
	const auto* Common = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const auto Type = Common ? Common->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
	{
		auto* Widget = GetSkillSlot(Definition.Slot);
		if (!Widget) continue;
		const auto* Binding = SkillInputBindings.FindByPredicate([&Definition](const auto& Value) { return Value.Slot == Definition.Slot; });
		if (!Binding)
		{
			Widget->SetHotKeyText(FText::GetEmpty());
			continue;
		}
		const auto* PlayerInput = Input ? Input->GetPlayerInput() : nullptr;
		const auto Mappings = PlayerInput ? PlayerInput->GetEnhancedActionMappingsView() : TConstArrayView<const FEnhancedActionKeyMapping>();
		const bool bGamepad = Type == ECommonInputType::Gamepad;
		const bool bUseGamepadAction = bGamepad && Binding && !Binding->GamepadAction.IsNull();
		const auto* Modifier = Binding && !bUseGamepadAction ? Binding->Modifier.LoadSynchronous() : nullptr;
		if (Binding && !bUseGamepadAction && !Binding->Modifier.IsNull() && !Modifier)
		{
			Widget->SetHotKeyText(NSLOCTEXT("SkillHUD", "Unmapped", "미지정"));
			continue;
		}
		const auto* Action = !Binding ? nullptr
			: (bUseGamepadAction ? Binding->GamepadAction.LoadSynchronous() : Binding->Action.LoadSynchronous());
		TArray<FKey> Keys;
		const FText Label = MVSkillHUDPresentation::MakeMappedKeyLabel(Mappings, Action, Modifier,
			bGamepad, Type == ECommonInputType::Touch, &Keys);
		TArray<UTexture2D*> Glyphs;
		for (const FKey& Key : Keys)
		{
			const auto* Asset = InputGlyphs.Find(Key);
			UTexture2D* Texture = Asset ? Asset->LoadSynchronous() : nullptr;
			if (!Texture)
			{
				Glyphs.Reset();
				break;
			}
			Glyphs.Add(Texture);
		}
		Widget->SetHotKeyGlyphs(Label, Glyphs);
	}
}

void UMVPlayerSkillHUDWidget::RefreshSkillSlots()
{
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
	{
		auto* Widget = GetSkillSlot(Definition.Slot);
		if (!Widget) continue;
		FMVSkillSlotRuntimeState State;
		const bool bAvailable = BoundCombatComponent.IsValid() && BoundCombatComponent->GetSkillSlotRuntimeState(Definition.Slot, State);
		if (bAvailable && State.bGaugeControlled) Widget->SetGaugeRuntimeState(State.ActiveStackIndex, State.GaugeRatio, State.bLoadoutAvailable);
		// 연계 다음 단계 입력 시간은 별도 작은 칸 대신 해당 칸 안에서 연계 색으로 돈다.
		else if (bAvailable && State.bChainTimerVisible && !State.bOnCooldown && State.ChainWindowRemaining > KINDA_SMALL_NUMBER)
			Widget->SetChainWindowRuntimeState(State.ActiveStackIndex, State.ChainWindowRemaining, State.ChainWindowDuration, State.bLoadoutAvailable);
		else Widget->SetRuntimeState(State.ActiveStackIndex, bAvailable ? State.CooldownRemaining : 0.0f, State.CooldownDuration, bAvailable && State.bLoadoutAvailable);
	}
}
