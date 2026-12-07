#include "UI/Window/MVWeaponSkillSelectionWindow.h"

#include "Character/PC/MVPlayerCharacter.h"
#include "Combat/Common/MVAbilityBase.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Blueprint/WidgetTree.h"
#include "Weapon/Skill/MVSkillSelectionData.h"
#include "System/MVWorldStateSubsystem.h"
#include "Components/Image.h"
#include "Components/MVActionComponent.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/MVWeaponComponent.h"
#include "Components/ScrollBox.h"
#include "Components/TextBlock.h"
#include "Components/RichTextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/UniformGridSlot.h"
#include "Internationalization/Regex.h"
#include "GameFramework/PlayerController.h"
#include "Tables/MVSkillDataTableColumn.h"
#include "UI/Base/MVHUDWidgetBase.h"
#include "UI/System/MVUISubsystem.h"
#include "Engine/GameInstance.h"
#include "CommonActionWidget.h"
#include "CommonInputSubsystem.h"
#include "CommonUITypes.h"
#include "UI/System/MVMenuInputHint.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIInputTypes.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"

#define LOCTEXT_NAMESPACE "MVWeaponPassiveSelection"

namespace
{
// 버튼이 KeyUp을 소비하더라도 창의 누름 잠금은 풀어 준다. 입력 자체는 소비하지 않는다.
class FMVSkillSelectionConfirmReleaseProcessor final : public IInputProcessor
{
public:
	explicit FMVSkillSelectionConfirmReleaseProcessor(TFunction<void(const FKeyEvent&)> InOnRelease)
		: OnRelease(MoveTemp(InOnRelease)) {}
	virtual void Tick(float, FSlateApplication&, TSharedRef<ICursor>) override {}
	virtual bool HandleKeyUpEvent(FSlateApplication&, const FKeyEvent& Event) override
	{
		OnRelease(Event);
		return false;
	}
private:
	TFunction<void(const FKeyEvent&)> OnRelease;
};

FText MVPassiveUIName(const FMVSkillDataTableColumn& Skill)
{
	return Skill.DisplayName.IsEmpty() ? LOCTEXT("Unnamed", "이름 없는 스킬") : Skill.DisplayName;
}

bool MVPassiveUIIsActive(const UMVCombatComponent& Combat, const FDataTableRowHandle& Row)
{
	const UMVAbilityBase* Active = Combat.GetActivePassiveSkill();
	return IsValid(Active) && Active->bAbilityActive && Combat.GetActivePassiveSkillRowHandle() == Row;
}

const FMVWeaponTableRow* MVPassiveUIFindWeapon(const TMap<FGameplayTag, FDataTableRowHandle>& Owned,
	const UMVWeaponComponent& Weapons, const FMVEquippedWeaponState& Equipped, FGameplayTag ItemTag)
{
	if (const auto* Handle = Owned.Find(ItemTag))
	{
		return Handle->GetRow<FMVWeaponTableRow>(TEXT("PassiveSelection.OwnedWeapon"));
	}
	if (Equipped.bValid && Equipped.EquippedStyle == EMVEquippedStyle::BareHand
		&& Equipped.WeaponTypeTag.IsValid() && Equipped.ItemTag == ItemTag)
	{
		return &Weapons.BareHandWeapon;
	}
	return nullptr;
}

void MVPassiveUISetArtwork(UImage& Image, const TSoftObjectPtr<UTexture2D>& Artwork, UTexture2D* Fallback)
{
	// 이전 비동기 요청을 취소하고 새 그림이 준비될 때까지 대체 그림을 표시한다.
	Image.SetBrushFromTexture(Fallback, true);
	if (!Artwork.IsNull())
	{
		Image.SetBrushFromSoftTexture(Artwork, true);
	}
	Image.SetVisibility(Artwork.IsNull() && !Fallback ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
}
}

void UMVPassiveCandidateEntryWidget::SetWeapon(const FMVWeaponTableRow& Weapon, bool bEquipped, UTexture2D* MissingArtwork)
{
	CandidateName->SetText(Weapon.DisplayName.IsEmpty() ? FText::FromName(Weapon.ItemTag.GetTagName()) : Weapon.DisplayName);
	CandidateState->SetText(bEquipped ? LOCTEXT("EquippedWeapon", "장착 중") : FText::GetEmpty());
	MVPassiveUISetArtwork(*CandidateIcon, Weapon.Icon, MissingArtwork);
	SetPreviewed(false);
}

void UMVSkillSlotTabButton::InitializeSlot(UWidgetTree& Tree, const FMVSkillSlotDefinition& Definition, const FSlateFontInfo& Font)
{
	SkillSlotValue = Definition.Slot;
	InitIsFocusable(true);
	auto* Content = Tree.ConstructWidget<UHorizontalBox>();
	auto* Ring = Tree.ConstructWidget<UBorder>();
	Ring->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0.04f, 0.04f, 0.04f, 0.4f), 40.0f, FLinearColor(0.42f, 0.42f, 0.42f), 1.5f));
	Ring->SetPadding(FMargin(6));
	IconImage = Tree.ConstructWidget<UImage>();
	Ring->SetContent(IconImage);
	auto* Size = Tree.ConstructWidget<USizeBox>();
	Size->SetWidthOverride(80);
	Size->SetHeightOverride(80);
	Size->SetContent(Ring);
	Content->AddChildToHorizontalBox(Size)->SetVerticalAlignment(VAlign_Center);
	SlotLabel = Tree.ConstructWidget<UTextBlock>();
	SlotLabel->SetText(Definition.DisplayName);
	SlotLabel->SetFont(Font);
	auto* LabelSize = Tree.ConstructWidget<USizeBox>();
	LabelSize->SetWidthOverride(110);
	LabelSize->SetContent(SlotLabel);
	auto* LabelSlot = Content->AddChildToHorizontalBox(LabelSize);
	LabelSlot->SetPadding(FMargin(20, 0, 8, 0));
	LabelSlot->SetVerticalAlignment(VAlign_Center);
	Details = Tree.ConstructWidget<UVerticalBox>();
	SkillName = Tree.ConstructWidget<UTextBlock>();
	SkillName->SetFont(Font);
	SkillName->SetAutoWrapText(true);
	SkillState = Tree.ConstructWidget<UTextBlock>();
	auto StateFont = Font;
	StateFont.Size = 16;
	SkillState->SetFont(StateFont);
	Details->AddChildToVerticalBox(SkillName);
	Details->AddChildToVerticalBox(SkillState);
	auto* DetailSlot = Content->AddChildToHorizontalBox(Details);
	DetailSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	DetailSlot->SetVerticalAlignment(VAlign_Center);
	SetContent(Content);
	CastChecked<UButtonSlot>(Content->Slot)->SetHorizontalAlignment(HAlign_Fill);
	FButtonStyle Style;
	const FSlateRoundedBoxBrush Base(FLinearColor(1, 1, 1, 0.55f), 2);
	Style.SetNormal(Base).SetHovered(Base).SetPressed(Base).SetNormalPadding(FMargin(8, 4)).SetPressedPadding(FMargin(8, 4));
	SetStyle(Style);
	OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
	SetSlotSelected(false);
}

void UMVSkillSlotTabButton::HandleClicked() { OnSlotChosen.Broadcast(SkillSlotValue); }

void UMVSkillSlotTabButton::SetSlotSelected(const bool bSelected)
{
	SetBackgroundColor(bSelected ? FLinearColor(0.25f, 0.20f, 0.12f, 0.8f) : FLinearColor(0, 0, 0, 0));
	const FSlateColor Color(bSelected ? FLinearColor(1, 0.87f, 0.63f) : FLinearColor(0.82f, 0.82f, 0.82f));
	SlotLabel->SetColorAndOpacity(Color);
	SkillName->SetColorAndOpacity(Color);
	SkillState->SetColorAndOpacity(FSlateColor(FLinearColor(0.65f, 0.60f, 0.48f)));
}

void UMVSkillSlotTabButton::SetSlotIcon(const TSoftObjectPtr<UTexture2D>& Icon, UTexture2D* Fallback)
{
	if (IconImage) MVPassiveUISetArtwork(*IconImage, Icon, Fallback);
}

void UMVSkillSlotTabButton::SetSlotDetails(const FText& Name, const FText& State, bool bShowDetails)
{
	SkillName->SetText(Name);
	SkillState->SetText(State);
	SkillState->SetVisibility(State.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	Details->SetVisibility(bShowDetails ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

FMVSkillSelectionContext UMVWeaponSkillSelectionWindow::MakeSelectionContext() const
{
	FMVSkillSelectionContext Context;
	Context.ItemTag = ViewedItemTag;
	Context.WeaponType = ViewedWeaponType;
	Context.Slot = ViewedSlot;
	if (auto* Player = ViewedPlayer.Get())
	{
		const auto& Weapons = *Player->WeaponComponent;
		if (const auto* Weapon = MVPassiveUIFindWeapon(Weapons.GetOwnedWeapons(), Weapons, Weapons.GetEquippedWeaponState(), ViewedItemTag))
			Context.Style = Weapon->EquippedStyle;
	}
	return Context;
}

void UMVWeaponSkillSelectionWindow::BuildSlotTabs()
{
	SlotTabs->ClearChildren();
	SlotButtons.Reset();
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
	{
		auto* Tab = WidgetTree->ConstructWidget<UMVSkillSlotTabButton>();
		auto Font = PreviewDescription->GetCurrentDefaultTextStyle().Font;
		Font.Size = 24;
		Tab->InitializeSlot(*WidgetTree, Definition, Font);
		Tab->OnSlotChosen.AddUObject(this, &ThisClass::SelectSkillSlot);
		Tab->OnReceivedFocus.BindUObject(this, &ThisClass::BrowseSkillSlot, Definition.Slot);
		SlotTabs->AddChildToVerticalBox(Tab)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		SlotButtons.Add(Tab);
	}
}

void UMVWeaponSkillSelectionWindow::RefreshSlotTabs()
{
	auto* Player = ViewedPlayer.Get();
	if (auto* TabsCanvasSlot = Cast<UCanvasPanelSlot>(SlotTabs->Slot))
	{
		TabsCanvasSlot->SetAnchors(FAnchors(0.04f, 0.22f, bCandidatesOpen ? 0.25f : 0.63f, 0.85f));
		TabsCanvasSlot->SetOffsets(FMargin(0));
	}
	for (UMVSkillSlotTabButton* Tab : SlotButtons)
	{
		Tab->SetSlotSelected(Tab->GetSkillSlot() == ViewedSlot);
		auto Context = MakeSelectionContext();
		Context.Slot = Tab->GetSkillSlot();
		FDataTableRowHandle Selected;
		const bool bSelected = Player && Player->WeaponComponent->GetSelectedSkill(Context, Selected);
		const auto* Data = bSelected ? Selected.GetRow<FMVSkillDataTableColumn>(TEXT("SkillSelection.TabIcon")) : nullptr;
		Tab->SetSlotIcon(Data ? Data->Icon : TSoftObjectPtr<UTexture2D>(), Data ? MissingArtwork : nullptr);
		FText State;
		if (Data && Player)
		{
			const auto Equipped = Player->WeaponComponent->GetEquippedWeaponState();
			const bool bCurrentScope = Equipped.bValid && (Context.Slot == EMVSkillSlot::PassiveSkill
				? Equipped.WeaponTypeTag == Context.WeaponType : Equipped.EquippedStyle == Context.Style);
			const bool bActive = Data->ImplementationState != EMVSkillImplementationState::Prototype && bCurrentScope
				&& (Context.Slot == EMVSkillSlot::PassiveSkill ? MVPassiveUIIsActive(*Player->CombatComponent, Selected)
					: Player->CombatComponent->IsSkillSlotExecutable(Context.Slot));
			State = bActive ? LOCTEXT("Equipped", "장착 중") : LOCTEXT("Selected", "선택됨");
		}
		Tab->SetSlotDetails(Data ? MVPassiveUIName(*Data) : LOCTEXT("OverviewEmpty", "미선택"), State, !bCandidatesOpen);
	}
}

void UMVWeaponSkillSelectionWindow::SelectSkillSlot(const EMVSkillSlot InSkillSlot)
{
	if (!IsActivated() || IsFadingOut() || bApplyingSelection || (InSkillSlot != EMVSkillSlot::PassiveSkill && !MVSkillSelectionData::IsActiveSlot(InSkillSlot))) return;
	PreviewedEntry.Reset();
	ViewedSlot = InSkillSlot;
	bCandidatesOpen = true;
	SetRequestMessage(FText::GetEmpty());
	RebuildCandidates();
}

void UMVWeaponSkillSelectionWindow::BrowseSkillSlot(const EMVSkillSlot InSkillSlot)
{
	if (!IsActivated() || IsFadingOut() || bApplyingSelection || bCandidatesOpen || ViewedSlot == InSkillSlot) return;
	ViewedSlot = InSkillSlot;
	ShowOverview();
}

void UMVWeaponSkillSelectionWindow::ShowOverview()
{
	bCandidatesOpen = false;
	PreviewedEntry.Reset();
	ResetCandidateEntries();
	CandidateList->SetVisibility(ESlateVisibility::Collapsed);
	ApplyButton->SetIsEnabled(false);
	ApplyButton->SetVisibility(ESlateVisibility::Collapsed);
	if (ConfirmInputHint) ConfirmInputHint->SetVisibility(ESlateVisibility::Collapsed);
	SharingScopeText->SetVisibility(ESlateVisibility::Collapsed);
	CandidateHeading->SetVisibility(ESlateVisibility::Collapsed);
	RefreshInputHints();
	RefreshSlotTabs();
	FDataTableRowHandle Selected;
	const auto* Player = ViewedPlayer.Get();
	const bool bSelected = Player && Player->WeaponComponent->GetSelectedSkill(MakeSelectionContext(), Selected);
	const auto* Skill = bSelected ? Selected.GetRow<FMVSkillDataTableColumn>(TEXT("SkillSelection.Overview")) : nullptr;
	if (Skill)
	{
		ShowSkillDetails(*Skill);
	}
	else
	{
		PreviewName->SetText(LOCTEXT("OverviewEmpty", "미선택"));
		SetDetailDescription(LOCTEXT("OpenSlotHint", "칸을 열어 기술을 선택하세요"));
		MVPassiveUISetArtwork(*PreviewImage, {}, nullptr);
	}
	UpdateNavigation();
}

bool UMVWeaponSkillSelectionWindow::NativeOnHandleBackAction()
{
	if (bApplyingSelection) return true;
	if (bCandidatesOpen && IsActivated() && !IsFadingOut())
	{
		ShowOverview();
		NativeGetDesiredFocusTarget()->SetUserFocus(GetOwningPlayer());
		return true;
	}
	return Super::NativeOnHandleBackAction();
}

void UMVWeaponSkillSelectionWindow::HandleSkillSelectionChanged(const FMVSkillSelectionContext& Scope)
{
	const auto Context = MakeSelectionContext();
	if (Scope.Style == Context.Style && (Scope.Slot != EMVSkillSlot::PassiveSkill || Scope.WeaponType == Context.WeaponType)) QueueRefresh();
}

void UMVWeaponSkillSelectionWindow::ShowSaveResult(const EMVSkillSelectionSaveStatus Status)
{
	if (Status == EMVSkillSelectionSaveStatus::NotRequested) return;
	LastSaveStatus = Status;
	RetrySaveButton->SetVisibility(Status == EMVSkillSelectionSaveStatus::Failed ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	switch (Status)
	{
	case EMVSkillSelectionSaveStatus::Saved: SetRequestMessage(LOCTEXT("Saved", "선택을 저장했습니다")); break;
	case EMVSkillSelectionSaveStatus::Failed: SetRequestMessage(LOCTEXT("SaveFailed", "선택됨 · 저장 실패. 다시 저장해 주세요")); break;
	case EMVSkillSelectionSaveStatus::Unavailable: SetRequestMessage(LOCTEXT("SaveUnavailable", "선택됨 · 저장 연결이 없습니다")); break;
	case EMVSkillSelectionSaveStatus::SuppressedDuringRestore: SetRequestMessage(LOCTEXT("SaveRestoring", "복원 중에는 저장할 수 없습니다")); break;
	default: break;
	}
	UpdateNavigation();
}

void UMVWeaponSkillSelectionWindow::ShowSelectionResult(const FMVSkillSelectionResult& Result)
{
	if (Result.IsSuccess())
	{
		SetRequestMessage(Result.bSelectionChanged ? LOCTEXT("SelectionChanged", "선택을 변경했습니다") : LOCTEXT("Unchanged", "이미 선택한 스킬입니다"));
		ShowSaveResult(Result.SaveStatus);
		return;
	}
	FText Message;
	switch (Result.Status)
	{
	case EMVSkillSelectionStatus::Locked: Message = LOCTEXT("LockedRequest", "아직 해금하지 않은 스킬입니다"); break;
	case EMVSkillSelectionStatus::CooldownActive: Message = LOCTEXT("Cooldown", "재사용 대기시간이 끝나면 변경할 수 있습니다"); break;
	case EMVSkillSelectionStatus::ChainActive: Message = LOCTEXT("Chain", "스킬 연계가 끝나면 변경할 수 있습니다"); break;
	case EMVSkillSelectionStatus::ProjectilePending: Message = LOCTEXT("Projectile", "발사한 공격이 모두 끝나면 변경할 수 있습니다"); break;
	case EMVSkillSelectionStatus::InvalidExecutionData: Message = LOCTEXT("InvalidDefinition", "스킬 자료에 오류가 있어 변경하지 않았습니다"); break;
	case EMVSkillSelectionStatus::ActionRunning: Message = LOCTEXT("ActionRunning", "행동이 끝나면 변경할 수 있습니다"); break;
	case EMVSkillSelectionStatus::ApplyFailed: Message = LOCTEXT("ApplyFailed", "효과 적용에 실패했습니다. 선택 상태를 확인해 주세요"); break;
	default: Message = LOCTEXT("InvalidRequest", "무기나 후보 상태가 바뀌었습니다. 다시 확인해 주세요"); break;
	}
	ShowSaveResult(Result.SaveStatus);
	SetRequestMessage(Result.SaveStatus == EMVSkillSelectionSaveStatus::Failed
		? FText::Format(LOCTEXT("ApplyAndSaveFailed", "{0}\n선택 기록 저장에도 실패했습니다"), Message) : Message);
}

void UMVWeaponSkillSelectionWindow::FinishSelectionRequest(const FMVSkillSelectionResult& Result)
{
	TGuardValue<bool> ApplyingGuard(bApplyingSelection, true);
	if (Result.IsSuccess())
	{
		ShowOverview();
		if (IsActivated() && GetOwningPlayer())
			NativeGetDesiredFocusTarget()->SetUserFocus(GetOwningPlayer());
	}
	else
	{
		RebuildCandidates();
	}
	ShowSelectionResult(Result);
}

void UMVWeaponSkillSelectionWindow::RetrySave()
{
	if (!IsActivated() || IsFadingOut() || bApplyingSelection || !ViewedPlayer.IsValid()) return;
	TGuardValue<bool> Guard(bApplyingSelection, true);
	const bool bRestoreFocus = RetrySaveButton && RetrySaveButton->HasUserFocus(GetOwningPlayer());
	ShowSaveResult(ViewedPlayer->WeaponComponent->RetrySkillSelectionSave());
	if (IsActivated() && bRestoreFocus && RetrySaveButton->GetVisibility() == ESlateVisibility::Collapsed)
		NativeGetDesiredFocusTarget()->SetUserFocus(GetOwningPlayer());
}

void UMVPassiveCandidateEntryWidget::SetCandidate(const FDataTableRowHandle& InHandle,
	const FMVSkillDataTableColumn& Data, const FText& State, bool bInCanApply, UTexture2D* MissingArtwork, bool bInSelected)
{
	SkillRow = InHandle;
	bClearSelection = false;
	bCanApply = bInCanApply;
	CandidateName->SetText(MVPassiveUIName(Data));
	CandidateState->SetText(State);
	EquippedMarker->SetVisibility(bInSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	CandidateRing->SetVisibility(ESlateVisibility::HitTestInvisible);
	CandidateRing->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0, 0, 0, 0), 52.0f, FLinearColor(0.42f, 0.42f, 0.42f), 1.5f));
	if (auto* Marker = Cast<UBorder>(PreviewMarker))
		Marker->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0, 0, 0, 0), 52.0f, FLinearColor(1, 0.85f, 0.50f), 2.0f));
	MVPassiveUISetArtwork(*CandidateIcon, Data.Icon, MissingArtwork);
	SetPreviewed(false);
}

void UMVPassiveCandidateEntryWidget::SetClearSelection(const FDataTableRowHandle& Selected)
{
	SkillRow = Selected;
	bClearSelection = true;
	SetMinDimensions(0, 60);
	CandidateRing->SetVisibility(ESlateVisibility::Hidden);
	EquippedMarker->SetVisibility(ESlateVisibility::Hidden);
	CandidateState->SetVisibility(ESlateVisibility::Collapsed);
	if (auto* NameSlot = Cast<UCanvasPanelSlot>(CandidateName->Slot))
	{
		NameSlot->SetAnchors(FAnchors(0, 0, 1, 1));
		NameSlot->SetOffsets(FMargin(8, 8, 8, 8));
	}
	if (auto* Marker = Cast<UBorder>(PreviewMarker))
	{
		auto* MarkerSlot = CastChecked<UCanvasPanelSlot>(Marker->Slot);
		MarkerSlot->SetAnchors(FAnchors(0, 0, 1, 1));
		MarkerSlot->SetOffsets(FMargin(0));
		Marker->SetBrush(FSlateRoundedBoxBrush(FLinearColor(0, 0, 0, 0), 2.0f, FLinearColor(1, 0.85f, 0.50f), 1.0f));
	}
	bCanApply = !Selected.IsNull();
	CandidateName->SetText(LOCTEXT("ClearSelection", "선택 해제"));
	CandidateState->SetText(bCanApply ? FText::GetEmpty() : LOCTEXT("NoSelection", "미선택"));
	MVPassiveUISetArtwork(*CandidateIcon, {}, nullptr);
	SetPreviewed(false);
}

void UMVPassiveCandidateEntryWidget::SetPreviewed(bool bPreviewed)
{
	CandidateName->SetColorAndOpacity(FSlateColor(bPreviewed
		? FLinearColor(1, 0.87f, 0.63f) : FLinearColor(0.84f, 0.84f, 0.82f)));
	if (PreviewMarker)
	{
		PreviewMarker->SetVisibility(bPreviewed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

bool UMVWeaponSkillSelectionWindow::CanOpenForPlayer(const APlayerController* Controller)
{
	const auto* Player = IsValid(Controller) && Controller->IsLocalController()
		? Cast<AMVPlayerCharacter>(Controller->GetPawn()) : nullptr;
	const auto* Transition = UMVFieldTransitionSubsystem::Get(Player);
	return IsValid(Player) && Player->WeaponComponent && Player->CombatComponent
		&& Player->StatComponent && Player->StatComponent->IsBaseStatsReady() && !Player->StatComponent->IsDead()
		&& Player->ActionComponent && !Player->ActionComponent->IsActionRunning()
		&& Transition && !Transition->IsTransitionRunning();
}

UMVWeaponSkillSelectionWindow::UMVWeaponSkillSelectionWindow(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	SetIsFocusable(true);
}

void UMVWeaponSkillSelectionWindow::NativeOnActivated()
{
	Super::NativeOnActivated();
	APlayerController* Controller = GetOwningPlayer();
	if (!CanOpenForPlayer(Controller))
	{
		DeactivateWidget();
		return;
	}
	if (!SlotTabs || !SharingScopeText || !CandidateHeading || !InputGuide || !RetrySaveButton || !CandidateEntryClass || !PreviousWeaponButton || !NextWeaponButton || !CandidateList || !CandidateContent || !CandidateGrid || !WeaponName || !PreviewName || !PreviewDescription || !PreviewImage || !ApplyButton)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: assign CandidateEntryClass and all required designer widgets."), *GetName());
		DeactivateWidget();
		return;
	}

	// 빈 영역 클릭도 창으로 전달해 게임 화면으로 초점이 빠지지 않게 한다.
	SetVisibility(ESlateVisibility::Visible);
	AMVPlayerCharacter* Player = CastChecked<AMVPlayerCharacter>(Controller->GetPawn());
	auto* Instance = GetGameInstance();
	if (auto* UI = Instance ? Instance->GetSubsystem<UMVUISubsystem>() : nullptr)
	{
		if (auto* HUD = UI->GetMainHUD())
		{
			SuppressedHUD = HUD;
			PreviousHUDVisibility = HUD->GetVisibility();
			HUD->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	ViewedPlayer = Player;
	ViewedSlot = EMVSkillSlot::PassiveSkill;
	bCandidatesOpen = false;
	bConfirmHeld = false;
	LastSaveStatus = EMVSkillSelectionSaveStatus::NotRequested;
	BuildSlotTabs();
	PreviousWeaponButton->OnClicked.AddUniqueDynamic(this, &ThisClass::BrowsePreviousWeapon);
	NextWeaponButton->OnClicked.AddUniqueDynamic(this, &ThisClass::BrowseNextWeapon);
	RetrySaveButton->SetVisibility(ESlateVisibility::Collapsed);
	RetrySaveButton->OnClicked.AddUniqueDynamic(this, &ThisClass::RetrySave);
	SkillChangedHandle = Player->WeaponComponent->OnSkillSelectionChanged.AddUObject(this, &ThisClass::HandleSkillSelectionChanged);
	Player->WeaponComponent->OnEquippedWeaponChanged.AddUniqueDynamic(this, &ThisClass::OnEquippedWeaponChanged);
	Player->WeaponComponent->OnOwnedWeaponsChanged.AddUniqueDynamic(this, &ThisClass::QueueRefresh);
	Player->WeaponComponent->OnPassiveOptionsChanged.AddUniqueDynamic(this, &ThisClass::QueueRefresh);
	Player->CombatComponent->OnActivePassiveChanged.AddUniqueDynamic(this, &ThisClass::QueueRefresh);
	Player->ActionComponent->OnActionStarted.AddUniqueDynamic(this, &ThisClass::OnPlayerActionStarted);
	Player->StatComponent->OnDamageApplied.AddUniqueDynamic(this, &ThisClass::OnPlayerDamageApplied);
	Player->StatComponent->OnDead.AddUniqueDynamic(this, &ThisClass::DeactivateWidget);
	Controller->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::OnPawnChanged);
	UMVFieldTransitionSubsystem::Get(Player)->OnFieldTransitionPhaseChanged.AddUniqueDynamic(this, &ThisClass::OnTransitionChanged);
	ApplyButton->OnClicked.AddUniqueDynamic(this, &ThisClass::ApplyPreviewedCandidate);
	RegisterConfirmInput();
	RefreshInputHints();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
		Input->OnInputMethodChangedNative.AddWeakLambda(this, [this](ECommonInputType) { RefreshInputHints(); });
	}
	SetRequestMessage(FText::GetEmpty());
	RefreshWeapons();
	if (const auto* State = UMVWorldStateSubsystem::Get(this); State && State->HasFailedActiveSave())
		ShowSaveResult(EMVSkillSelectionSaveStatus::Failed);
}

void UMVWeaponSkillSelectionWindow::OnEquippedWeaponChanged(const FMVEquippedWeaponState& Weapon)
{
	QueueRefresh();
}

void UMVWeaponSkillSelectionWindow::RefreshWeapons()
{
	auto* Player = ViewedPlayer.Get();
	if (!Player || !IsActivated()) return;
	if (auto* World = GetWorld()) World->GetTimerManager().ClearTimer(RefreshTimer);
	const auto& Weapons = *Player->WeaponComponent;
	const auto Equipped = Weapons.GetEquippedWeaponState();
	const auto Owned = Weapons.GetOwnedWeapons();
	const FGameplayTag Preferred = ViewedItemTag.IsValid() ? ViewedItemTag : Equipped.ItemTag;
	OwnedWeaponItems.Reset();
	for (const auto& Item : Owned)
	{
		if (MVPassiveUIFindWeapon(Owned, Weapons, Equipped, Item.Key)) OwnedWeaponItems.Add(Item.Key);
	}
	OwnedWeaponItems.Sort([](const FGameplayTag& A, const FGameplayTag& B) { return A.GetTagName().LexicalLess(B.GetTagName()); });
	if (Equipped.bValid && OwnedWeaponItems.Remove(Equipped.ItemTag)) OwnedWeaponItems.Insert(Equipped.ItemTag, 0);
	const bool bMultiple = OwnedWeaponItems.Num() > 1;
	PreviousWeaponButton->SetVisibility(bMultiple ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	NextWeaponButton->SetVisibility(bMultiple ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const FGameplayTag Target = OwnedWeaponItems.Contains(Preferred) ? Preferred
		: (OwnedWeaponItems.IsEmpty() ? FGameplayTag() : OwnedWeaponItems[0]);
	BrowseWeapon(Target, true);
}

void UMVWeaponSkillSelectionWindow::BrowseWeapon(FGameplayTag ItemTag, bool bFocusSlot)
{
	auto* Player = ViewedPlayer.Get();
	if (!Player || !IsActivated() || IsFadingOut() || bApplyingSelection) return;
	const auto& Weapons = *Player->WeaponComponent;
	const auto Equipped = Weapons.GetEquippedWeaponState();
	const auto* Item = MVPassiveUIFindWeapon(Weapons.GetOwnedWeapons(), Weapons, Equipped, ItemTag);
	if (ViewedItemTag != ItemTag)
	{
		bCandidatesOpen = false;
		PreviewedEntry.Reset();
	}
	ViewedItemTag = Item ? ItemTag : FGameplayTag();
	ViewedWeaponType = Item ? Item->WeaponTypeTag : FGameplayTag();
	WeaponName->SetText(Item ? FText::Format(LOCTEXT("ViewedWeapon", "{0}  ({1}/{2}) {3}"),
		Item->DisplayName.IsEmpty() ? FText::FromName(ItemTag.GetTagName()) : Item->DisplayName,
		FText::AsNumber(OwnedWeaponItems.IndexOfByKey(ItemTag) + 1), FText::AsNumber(OwnedWeaponItems.Num()),
		Equipped.bValid && Equipped.ItemTag == ItemTag ? LOCTEXT("EquippedWeapon", "장착 중") : FText::GetEmpty())
		: LOCTEXT("NoOwnedWeapon", "보유 무기 없음"));
	SlotTabs->SetIsEnabled(Item != nullptr);
	if (!Item) bCandidatesOpen = false;
	SetRequestMessage(FText::GetEmpty());
	RebuildCandidates(bFocusSlot);
}

void UMVWeaponSkillSelectionWindow::BrowsePreviousWeapon() { CycleWeapon(-1); }
void UMVWeaponSkillSelectionWindow::BrowseNextWeapon() { CycleWeapon(1); }

void UMVWeaponSkillSelectionWindow::CycleWeapon(int32 Direction)
{
	if (!IsActivated() || IsFadingOut() || bApplyingSelection || OwnedWeaponItems.Num() < 2) return;
	const int32 Current = OwnedWeaponItems.IndexOfByKey(ViewedItemTag);
	if (Current == INDEX_NONE) { RefreshWeapons(); return; }
	bCandidatesOpen = false;
	BrowseWeapon(OwnedWeaponItems[(Current + Direction + OwnedWeaponItems.Num()) % OwnedWeaponItems.Num()], true);
}

void UMVWeaponSkillSelectionWindow::RebuildCandidates(bool bFocusCandidates)
{
	AMVPlayerCharacter* Player = ViewedPlayer.Get();
	if (!Player || !IsActivated())
	{
		return;
	}
	if (!bCandidatesOpen)
	{
		ShowOverview();
		if (bFocusCandidates) NativeGetDesiredFocusTarget()->SetUserFocus(GetOwningPlayer());
		return;
	}
	CandidateList->SetVisibility(ESlateVisibility::Visible);
	ApplyButton->SetVisibility(ESlateVisibility::Visible);
	if (ConfirmInputHint) ConfirmInputHint->SetVisibility(ESlateVisibility::HitTestInvisible);
	SharingScopeText->SetVisibility(ESlateVisibility::HitTestInvisible);
	CandidateHeading->SetVisibility(ESlateVisibility::HitTestInvisible);
	for (const auto& Definition : MVSkillSelectionData::GetSlots())
	{
		if (Definition.Slot == ViewedSlot) CandidateHeading->SetText(FText::Format(LOCTEXT("SlotCandidates", "{0} 후보"), Definition.DisplayName));
	}
	RefreshInputHints();
	const auto* PreviousPreview = PreviewedEntry.Get();
	const FDataTableRowHandle PreferredRow = PreviousPreview ? PreviousPreview->GetSkillRow() : FDataTableRowHandle();
	const bool bPreferClear = PreviousPreview && PreviousPreview->IsClearSelection();
	PreviewedEntry.Reset();
	ApplyButton->SetIsEnabled(false);
	ResetCandidateEntries();
	const UMVWeaponComponent& Weapons = *Player->WeaponComponent;
	const auto Context = MakeSelectionContext();
	const auto Equipped = Weapons.GetEquippedWeaponState();
	const bool bCurrentScope = Equipped.bValid && (ViewedSlot == EMVSkillSlot::PassiveSkill
		? Equipped.WeaponTypeTag == Context.WeaponType : Equipped.EquippedStyle == Context.Style);
	FDataTableRowHandle Selected;
	const bool bHasSelection = Weapons.GetSelectedSkill(Context, Selected);
	UMVPassiveCandidateEntryWidget* Initial = nullptr;
	RefreshSlotTabs();
	SharingScopeText->SetText(ViewedSlot == EMVSkillSlot::PassiveSkill
		? LOCTEXT("TypeScope", "이 무기 종류에 공통 적용") : LOCTEXT("StyleScope", "이 무기 스타일에 공통 적용"));
	auto Candidates = Weapons.GetSkillCandidates(Context);
	Candidates.StableSort([](const FMVSkillSelectionCandidate& A, const FMVSkillSelectionCandidate& B)
	{
		return A.bSelected && !B.bSelected;
	});
	for (const auto& Candidate : Candidates)
	{
		const auto* Skill = Candidate.Row.GetRow<FMVSkillDataTableColumn>(TEXT("SkillSelection.Candidate"));
		if (!Skill) continue;
		auto* Entry = CreateWidget<UMVPassiveCandidateEntryWidget>(GetOwningPlayer(), CandidateEntryClass);
		if (!Entry) continue;
		const bool bPrototype = Candidate.ImplementationState == EMVSkillImplementationState::Prototype;
		const bool bApplied = Candidate.bSelected && bCurrentScope && !bPrototype && (ViewedSlot == EMVSkillSlot::PassiveSkill
			? MVPassiveUIIsActive(*Player->CombatComponent, Candidate.Row) : Player->CombatComponent->IsSkillSlotExecutable(ViewedSlot));
		FText State;
		if (!Candidate.bUnlocked)
			State = FText::Format(LOCTEXT("LockedCost", "잠김 · 필요 포인트 {0}"), FText::AsNumber(Candidate.RequiredPoints));
		else if (Candidate.bSelected)
			State = bApplied ? LOCTEXT("Equipped", "장착 중") : LOCTEXT("Selected", "선택됨");
		if (bPrototype)
			State = FText::Format(LOCTEXT("PrototypeState", "{0} 준비 중 · 전투 사용 불가"), State);
		const bool bCanApply = Candidate.bUnlocked && !Candidate.bSelected;
		Entry->SetCandidate(Candidate.Row, *Skill, State, bCanApply, MissingArtwork, Candidate.bSelected);
		AddEntry(Entry);
		if (!Initial) Initial = Entry;
		if (!bPreferClear && !PreferredRow.IsNull() && Candidate.Row == PreferredRow) Initial = Entry;
	}
	if (ViewedSlot == EMVSkillSlot::PassiveSkill && (Initial || bHasSelection))
	{
		if (auto* Clear = CreateWidget<UMVPassiveCandidateEntryWidget>(GetOwningPlayer(), CandidateEntryClass))
		{
			Clear->SetClearSelection(Selected);
			AddEntry(Clear);
			if (!Initial || bPreferClear) Initial = Clear;
		}
	}
	if (Initial)
	{
		PreviewCandidate(Initial);
		if (bFocusCandidates)
		{
			Initial->SetUserFocus(GetOwningPlayer());
		}
	}
	else
	{
		PreviewName->SetText(LOCTEXT("Empty", "등록된 스킬 없음"));
		SetDetailDescription(FText::GetEmpty());
		MVPassiveUISetArtwork(*PreviewImage, {}, nullptr);
		if (bFocusCandidates)
		{
			NativeGetDesiredFocusTarget()->SetUserFocus(GetOwningPlayer());
		}
	}
	UpdateNavigation();
}

void UMVWeaponSkillSelectionWindow::ResetCandidateEntries()
{
	PreviewedEntry.Reset();
	CandidateEntries.Reset();
	if (CandidateGrid) CandidateGrid->ClearChildren();
	if (ClearEntry) ClearEntry->RemoveFromParent();
	ClearEntry = nullptr;
}

bool UMVWeaponSkillSelectionWindow::IsCurrentCandidate(const UMVPassiveCandidateEntryWidget* Entry) const
{
	return IsValid(Entry) && (CandidateEntries.Contains(Entry) || ClearEntry == Entry);
}

void UMVWeaponSkillSelectionWindow::AddEntry(UMVPassiveCandidateEntryWidget* Entry)
{
	if (Entry->IsClearSelection())
	{
		ClearEntry = Entry;
		CandidateContent->AddChildToVerticalBox(Entry);
	}
	else
	{
		const int32 Index = CandidateEntries.Add(Entry);
		auto* GridSlot = CandidateGrid->AddChildToUniformGrid(Entry, Index / CandidateColumns, Index % CandidateColumns);
		GridSlot->SetHorizontalAlignment(HAlign_Fill);
		GridSlot->SetVerticalAlignment(VAlign_Fill);
	}
	Entry->OnClicked().AddUObject(this, &ThisClass::PreviewCandidate, Entry);
	Entry->OnFocusReceived().AddUObject(this, &ThisClass::PreviewCandidate, Entry);
}

void UMVWeaponSkillSelectionWindow::UpdateCandidateColumns(float Width)
{
	if (Width <= 0) return;
	const int32 Columns = FMath::Clamp(FMath::FloorToInt(Width / 170.0f), 1, 3);
	if (Columns == CandidateColumns) return;
	CandidateColumns = Columns;
	for (int32 Index = 0; Index < CandidateEntries.Num(); ++Index)
	{
		auto* GridSlot = CastChecked<UUniformGridSlot>(CandidateEntries[Index]->Slot);
		GridSlot->SetRow(Index / Columns);
		GridSlot->SetColumn(Index % Columns);
	}
	UpdateNavigation();
}

void UMVWeaponSkillSelectionWindow::NativeTick(const FGeometry& Geometry, float DeltaTime)
{
	Super::NativeTick(Geometry, DeltaTime);
	if (bCandidatesOpen) UpdateCandidateColumns(CandidateList->GetCachedGeometry().GetLocalSize().X);
}

void UMVWeaponSkillSelectionWindow::PreviewCandidate(UMVPassiveCandidateEntryWidget* Entry)
{
	if (!bCandidatesOpen || !IsActivated() || IsFadingOut() || !IsCurrentCandidate(Entry) || PreviewedEntry.Get() == Entry)
	{
		return;
	}
	const FDataTableRowHandle& Row = Entry->GetSkillRow();
	const auto* Skill = Row.IsNull() ? nullptr : Row.GetRow<FMVSkillDataTableColumn>(TEXT("PassiveSelection.Preview"));
	if (!Skill && !Entry->IsClearSelection())
	{
		return;
	}
	if (auto* Previous = PreviewedEntry.Get())
	{
		Previous->SetPreviewed(false);
	}
	PreviewedEntry = Entry;
	SetRequestMessage(FText::GetEmpty());
	Entry->SetPreviewed(true);
	ApplyButton->SetIsEnabled(Entry->CanApply());
	CandidateList->ScrollWidgetIntoView(Entry, false);
	UpdateNavigation();
	if (Entry->IsClearSelection())
	{
		PreviewName->SetText(LOCTEXT("ClearSelection", "선택 해제"));
		if (Skill)
		{
			SetDetailDescription(FText::Format(LOCTEXT("ClearNamed", "적용을 누르면 ‘{0}’ 패시브를 해제합니다."), MVPassiveUIName(*Skill)));
		}
		else
		{
			SetDetailDescription(Entry->CanApply() ? LOCTEXT("ClearSaved", "적용을 누르면 현재 무기의 패시브 선택을 해제합니다.")
				: LOCTEXT("AlreadyClear", "현재 선택한 패시브가 없습니다."));
		}
		MVPassiveUISetArtwork(*PreviewImage, {}, nullptr);
		return;
	}
	ShowSkillDetails(*Skill);
}

void UMVWeaponSkillSelectionWindow::SetDetailDescription(const FText& Text)
{
	if (!PreviewDescription->GetTextStyleSet())
	{
		auto* Styles = NewObject<UDataTable>(PreviewDescription);
		Styles->RowStruct = FRichTextStyleRow::StaticStruct();
		FRichTextStyleRow Default;
		Default.TextStyle = PreviewDescription->GetCurrentDefaultTextStyle();
		Styles->AddRow(TEXT("Default"), Default);
		FRichTextStyleRow Value = Default;
		Value.TextStyle.SetColorAndOpacity(FSlateColor(FLinearColor(1, 0.87f, 0.63f)));
		Styles->AddRow(TEXT("Value"), Value);
		PreviewDescription->SetTextStyleSet(Styles);
	}
	const FString Plain = Text.ToString();
	const auto Escape = [](FString Part)
	{
		return Part.Replace(TEXT("&"), TEXT("&amp;")).Replace(TEXT("<"), TEXT("&lt;")).Replace(TEXT(">"), TEXT("&gt;"));
	};
	const FRegexPattern Pattern(TEXT("[+-]?[0-9]+(?:[.,][0-9]+)?(?:%|초|회|개|배|cm|m)?"));
	FRegexMatcher Matcher(Pattern, Plain);
	FString Markup;
	int32 Offset = 0;
	while (Matcher.FindNext())
	{
		Markup += Escape(Plain.Mid(Offset, Matcher.GetMatchBeginning() - Offset));
		Markup += TEXT("<Value>") + Escape(Matcher.GetCaptureGroup(0)) + TEXT("</>");
		Offset = Matcher.GetMatchEnding();
	}
	Markup += Escape(Plain.Mid(Offset));
	PreviewDescription->SetText(FText::FromString(Markup));
}

void UMVWeaponSkillSelectionWindow::ShowSkillDetails(const FMVSkillDataTableColumn& Skill)
{
	PreviewName->SetText(MVPassiveUIName(Skill));
	const FText Description = Skill.Description.IsEmpty() ? LOCTEXT("NoDescription", "등록된 설명이 없습니다") : Skill.Description;
	SetDetailDescription(Skill.ImplementationState == EMVSkillImplementationState::Prototype
		? FText::Format(LOCTEXT("PrototypeDescription", "준비 중 · 전투 사용 불가\n{0}"), Description) : Description);
	MVPassiveUISetArtwork(*PreviewImage, Skill.PreviewImage.IsNull() ? Skill.Icon : Skill.PreviewImage, MissingArtwork);
}

void UMVWeaponSkillSelectionWindow::ApplyPreviewedCandidate()
{
	AMVPlayerCharacter* Player = ViewedPlayer.Get();
	const auto* Entry = PreviewedEntry.Get();
	if (!bCandidatesOpen || !IsActivated() || IsFadingOut() || bApplyingSelection || !Player || !IsCurrentCandidate(Entry) || !Entry->CanApply())
	{
		return;
	}
	auto* Controller = GetOwningPlayer();
	if (!CanOpenForPlayer(Controller) || Controller->GetPawn() != Player)
	{
		DeactivateWidget();
		return;
	}

	UMVWeaponComponent& Weapons = *Player->WeaponComponent;
	const FMVEquippedWeaponState Weapon = Weapons.GetEquippedWeaponState();
	const auto* Item = MVPassiveUIFindWeapon(Weapons.GetOwnedWeapons(), Weapons, Weapon, ViewedItemTag);
	if (!Item || (ViewedSlot == EMVSkillSlot::PassiveSkill && !ViewedWeaponType.IsValid()) || Item->WeaponTypeTag != ViewedWeaponType)
	{
		RefreshWeapons();
		SetRequestMessage(LOCTEXT("WeaponChanged", "무기 상태가 바뀌었습니다. 다시 선택해 주세요."));
		return;
	}
	const auto Context = MakeSelectionContext();
	FDataTableRowHandle Selected;
	if (Entry->IsClearSelection() && (!Weapons.GetSelectedSkill(Context, Selected) || Selected != Entry->GetSkillRow()))
	{
		RebuildCandidates();
		SetRequestMessage(LOCTEXT("SelectionChanged", "선택 상태가 바뀌었습니다. 다시 확인해 주세요"));
		return;
	}
	FMVSkillSelectionResult Result;
	{
		TGuardValue<bool> ApplyingGuard(bApplyingSelection, true);
		Result = Weapons.TrySelectSkill(Context, Entry->IsClearSelection() ? FDataTableRowHandle() : Entry->GetSkillRow());
	}
	if (auto* World = GetWorld()) World->GetTimerManager().ClearTimer(RefreshTimer);
	if (!IsActivated() || ViewedPlayer.Get() != Player) return;
	FinishSelectionRequest(Result);
}

void UMVWeaponSkillSelectionWindow::QueueRefresh()
{
	if (bApplyingSelection || !IsActivated() || IsFadingOut() || !GetWorld() || RefreshTimer.IsValid())
	{
		return;
	}
	RefreshTimer = GetWorld()->GetTimerManager().SetTimerForNextTick(this, &ThisClass::RefreshWeapons);
}

void UMVWeaponSkillSelectionWindow::SetRequestMessage(const FText& Message)
{
	if (RequestMessage)
	{
		const FText Display = Message.IsEmpty() && LastSaveStatus == EMVSkillSelectionSaveStatus::Failed
			? LOCTEXT("PendingSave", "저장하지 못한 선택이 있습니다. 다시 저장해 주세요") : Message;
		RequestMessage->SetText(Display);
		RequestMessage->SetVisibility(Display.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
}

void UMVWeaponSkillSelectionWindow::UpdateNavigation()
{
	UWidget* Candidate = PreviewedEntry.Get();
	if (!Candidate) Candidate = CandidateEntries.IsEmpty() ? static_cast<UWidget*>(ClearEntry.Get()) : CandidateEntries[0].Get();
	UWidget* Weapon = PreviousWeaponButton->GetVisibility() == ESlateVisibility::Visible ? PreviousWeaponButton.Get() : nullptr;
	UWidget* Retry = RetrySaveButton && RetrySaveButton->GetVisibility() == ESlateVisibility::Visible ? RetrySaveButton.Get() : nullptr;
	UWidget* ActiveTab = this;
	for (UMVSkillSlotTabButton* Tab : SlotButtons) if (Tab->GetSkillSlot() == ViewedSlot) ActiveTab = Tab;
	const auto SetSkillNavigationTarget = [](UWidget* From, EUINavigation Direction, UWidget* To)
	{
		if (To && To != From) From->SetNavigationRuleExplicit(Direction, To);
		else From->SetNavigationRuleBase(Direction, EUINavigationRule::Stop);
	};
	for (EUINavigation Direction : {EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down})
		SetNavigationRuleBase(Direction, bCandidatesOpen ? EUINavigationRule::Stop : EUINavigationRule::Escape);

	if (bCandidatesOpen)
	{
		// 후보 밖을 클릭하거나 Tab으로 가리킨 뒤에도 방향키는 열린 후보 안으로 돌려준다.
		UWidget* Return = Candidate ? Candidate : this;
		const auto RouteSkillDirectionsIntoCandidates = [&](UWidget* Control)
		{
			if (!Control) return;
			for (EUINavigation Direction : {EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down})
				SetSkillNavigationTarget(Control, Direction, Return);
		};
		for (UMVSkillSlotTabButton* Tab : SlotButtons) RouteSkillDirectionsIntoCandidates(Tab);
		RouteSkillDirectionsIntoCandidates(PreviousWeaponButton);
		RouteSkillDirectionsIntoCandidates(NextWeaponButton);
		RouteSkillDirectionsIntoCandidates(ApplyButton);
		RouteSkillDirectionsIntoCandidates(RetrySaveButton);
		for (int32 Index = 0; Index < CandidateEntries.Num(); ++Index)
		{
			auto* Entry = CandidateEntries[Index].Get();
			const int32 Column = Index % CandidateColumns;
			const int32 Row = Index / CandidateColumns;
			const int32 LastRow = (CandidateEntries.Num() - 1) / CandidateColumns;
			UWidget* Below = ClearEntry.Get();
			if (Row < LastRow) Below = CandidateEntries[FMath::Min(Index + CandidateColumns, CandidateEntries.Num() - 1)];
			SetSkillNavigationTarget(Entry, EUINavigation::Up, Row > 0 ? CandidateEntries[Index - CandidateColumns].Get() : nullptr);
			SetSkillNavigationTarget(Entry, EUINavigation::Down, Below);
			SetSkillNavigationTarget(Entry, EUINavigation::Left, Column > 0 ? CandidateEntries[Index - 1].Get() : nullptr);
			SetSkillNavigationTarget(Entry, EUINavigation::Right, Column + 1 < CandidateColumns && Index + 1 < CandidateEntries.Num()
				? CandidateEntries[Index + 1].Get() : nullptr);
		}
		if (ClearEntry)
		{
			SetSkillNavigationTarget(ClearEntry, EUINavigation::Up, CandidateEntries.IsEmpty() ? nullptr : CandidateEntries.Last().Get());
			for (EUINavigation Direction : {EUINavigation::Left, EUINavigation::Right, EUINavigation::Down})
				ClearEntry->SetNavigationRuleBase(Direction, EUINavigationRule::Stop);
		}
		return;
	}

	for (int32 Index = 0; Index < SlotButtons.Num(); ++Index)
	{
		auto* Tab = SlotButtons[Index].Get();
		SetSkillNavigationTarget(Tab, EUINavigation::Up, Index > 0 ? SlotButtons[Index - 1].Get() : Weapon);
		SetSkillNavigationTarget(Tab, EUINavigation::Down, Index + 1 < SlotButtons.Num() ? SlotButtons[Index + 1].Get() : Retry);
		SetSkillNavigationTarget(Tab, EUINavigation::Left, Weapon);
		SetSkillNavigationTarget(Tab, EUINavigation::Right, Weapon ? NextWeaponButton.Get() : nullptr);
	}
	PreviousWeaponButton->SetNavigationRuleExplicit(EUINavigation::Right, NextWeaponButton);
	NextWeaponButton->SetNavigationRuleExplicit(EUINavigation::Left, PreviousWeaponButton);
	PreviousWeaponButton->SetNavigationRuleExplicit(EUINavigation::Down, ActiveTab);
	NextWeaponButton->SetNavigationRuleExplicit(EUINavigation::Down, ActiveTab);
	PreviousWeaponButton->SetNavigationRuleBase(EUINavigation::Left, EUINavigationRule::Stop);
	PreviousWeaponButton->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);
	NextWeaponButton->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	NextWeaponButton->SetNavigationRuleBase(EUINavigation::Up, EUINavigationRule::Stop);
	ApplyButton->SetNavigationRuleExplicit(EUINavigation::Up, ActiveTab);
	ApplyButton->SetNavigationRuleExplicit(EUINavigation::Left, ActiveTab);
	ApplyButton->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
	if (Retry) ApplyButton->SetNavigationRuleExplicit(EUINavigation::Down, Retry);
	else ApplyButton->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
	if (Retry)
	{
		Retry->SetNavigationRuleExplicit(EUINavigation::Up, ActiveTab);
		Retry->SetNavigationRuleExplicit(EUINavigation::Left, ActiveTab);
		Retry->SetNavigationRuleBase(EUINavigation::Right, EUINavigationRule::Stop);
		Retry->SetNavigationRuleBase(EUINavigation::Down, EUINavigationRule::Stop);
	}
}

void UMVWeaponSkillSelectionWindow::RegisterConfirmInput()
{
	if (!ConfirmReleaseProcessor && FSlateApplication::IsInitialized())
	{
		const TWeakObjectPtr<UMVWeaponSkillSelectionWindow> WeakThis(this);
		ConfirmReleaseProcessor = MakeShared<FMVSkillSelectionConfirmReleaseProcessor>([WeakThis](const FKeyEvent& Event)
		{
			if (auto* Window = WeakThis.Get(); Window && Window->IsActivated() && Window->IsConfirmKey(Event.GetKey()))
				Window->HandleConfirmInput(IE_Released);
		});
		FSlateApplication::Get().RegisterInputPreProcessor(ConfirmReleaseProcessor, 0);
	}
	const UCommonInputSettings& Settings = ICommonInputModule::GetSettings();
	const FDataTableRowHandle ConfirmAction = Settings.GetDefaultClickAction();
	if (!ConfirmAction.IsNull())
	{
		for (EInputEvent Event : { IE_Pressed, IE_Repeat, IE_Released })
		{
			FBindUIActionArgs Args(ConfirmAction, false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleConfirmInput, Event));
			Args.InputMode = ECommonInputMode::Menu;
			Args.KeyEvent = Event;
			Args.bConsumeInput = true;
			const FUIActionBindingHandle Handle = RegisterUIActionBinding(Args);
			if (Handle.IsValid())
			{
				ConfirmInputBindings.Add(Handle);
			}
		}
	}
	if (ConfirmInputHint)
	{
		ConfirmInputHint->SetInputAction(ConfirmAction);
	}
	if (CancelInputHint)
	{
		CancelInputHint->SetInputAction(MVMenuInputHint::GetBackAction(GetOwningLocalPlayer()));
	}
}

void UMVWeaponSkillSelectionWindow::RefreshInputHints()
{
	const auto ConfirmAction = ICommonInputModule::GetSettings().GetDefaultClickAction();
	if (ConfirmInputHint)
	{
		const FSlateBrush Icon = ConfirmInputHint->GetIcon();
		const bool bHasIcon = Icon.DrawAs != ESlateBrushDrawType::NoDrawType
			&& (Icon.GetResourceObject() || !Icon.GetResourceName().IsNone());
		ConfirmInputHint->SetVisibility(bCandidatesOpen && bHasIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	const FText ConfirmLabel = bCandidatesOpen ? LOCTEXT("ApplyHint", "적용") : LOCTEXT("OpenSlot", "칸 열기");
	InputGuide->SetText(FText::Format(LOCTEXT("SkillInputGuide", "이동 · {0}"),
		MVMenuInputHint::MakeActionLabel(GetOwningLocalPlayer(), ConfirmAction, ConfirmLabel)));
	const FDataTableRowHandle Action = MVMenuInputHint::GetBackAction(GetOwningLocalPlayer());
	bool bHasIcon = false;
	if (CancelInputHint)
	{
		CancelInputHint->SetInputAction(Action);
		const FSlateBrush Icon = CancelInputHint->GetIcon();
		bHasIcon = Icon.DrawAs != ESlateBrushDrawType::NoDrawType
			&& (Icon.GetResourceObject() || !Icon.GetResourceName().IsNone());
	}
	if (CancelInputLabel)
	{
		const FText Label = LOCTEXT("BackHint", "돌아가기");
		CancelInputLabel->SetText(bHasIcon ? Label : MVMenuInputHint::MakeActionLabel(GetOwningLocalPlayer(), Action, Label));
	}
}

bool UMVWeaponSkillSelectionWindow::ConsumeConfirmPress(EInputEvent InputEvent)
{
	if (InputEvent == IE_Released)
	{
		bConfirmHeld = false;
		return false;
	}
	if (InputEvent != IE_Pressed || bConfirmHeld) return false;
	bConfirmHeld = true;
	return true;
}

void UMVWeaponSkillSelectionWindow::HandleConfirmInput(EInputEvent InputEvent)
{
	if (!ConsumeConfirmPress(InputEvent) || !IsActivated() || IsFadingOut() || bApplyingSelection) return;
	APlayerController* Controller = GetOwningPlayer();
	if (RetrySaveButton && RetrySaveButton->HasUserFocus(Controller))
	{
		RetrySave();
	}
	else if (SlotTabs && SlotTabs->HasUserFocusedDescendants(Controller))
	{
		for (UMVSkillSlotTabButton* Tab : SlotButtons) if (Tab->HasUserFocus(Controller)) { SelectSkillSlot(Tab->GetSkillSlot()); break; }
		NativeGetDesiredFocusTarget()->SetUserFocus(Controller);
	}
	else if (PreviousWeaponButton->HasUserFocus(Controller)) { BrowsePreviousWeapon(); }
	else if (NextWeaponButton->HasUserFocus(Controller)) { BrowseNextWeapon(); }
	else if (CandidateList->HasUserFocusedDescendants(Controller) || ApplyButton->HasUserFocus(Controller))
	{
		ApplyPreviewedCandidate();
	}
}

FReply UMVWeaponSkillSelectionWindow::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	FReply Reply = Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	if (!Reply.IsEventHandled() && IsActivated() && !IsFadingOut())
	{
		if (UWidget* FocusTarget = NativeGetDesiredFocusTarget())
		{
			return FReply::Handled().SetUserFocus(FocusTarget->TakeWidget(), EFocusCause::Mouse);
		}
	}
	return Reply;
}

bool UMVWeaponSkillSelectionWindow::IsConfirmKey(const FKey InKey) const
{
	const auto Action = ICommonInputModule::GetSettings().GetDefaultClickAction();
	const auto* Data = Action.GetRow<FCommonInputActionDataBase>(TEXT("SkillSelection.ConfirmKey"));
	if (!Data) return false;
	const auto* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const FName Gamepad = Input ? Input->GetCurrentGamepadName() : NAME_None;
	return Data->GetInputTypeInfo(ECommonInputType::MouseAndKeyboard, NAME_None).GetKey() == InKey
		|| Data->GetInputTypeInfo(ECommonInputType::Gamepad, Gamepad).GetKey() == InKey;
}

FReply UMVWeaponSkillSelectionWindow::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsActivated() && !IsFadingOut() && IsConfirmKey(InKeyEvent.GetKey()))
	{
		HandleConfirmInput(InKeyEvent.IsRepeat() ? IE_Repeat : IE_Pressed);
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

FReply UMVWeaponSkillSelectionWindow::NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsActivated() && IsConfirmKey(InKeyEvent.GetKey()))
	{
		HandleConfirmInput(IE_Released);
		return FReply::Handled();
	}
	return Super::NativeOnKeyUp(InGeometry, InKeyEvent);
}

void UMVWeaponSkillSelectionWindow::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	if (!bApplyingSelection) bConfirmHeld = false;
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
}

UWidget* UMVWeaponSkillSelectionWindow::NativeGetDesiredFocusTarget() const
{
	if (auto* Entry = PreviewedEntry.Get())
	{
		return Entry;
	}
	if (bCandidatesOpen) return const_cast<UMVWeaponSkillSelectionWindow*>(this);
	for (UMVSkillSlotTabButton* Tab : SlotButtons) if (Tab && SlotTabs->GetIsEnabled() && Tab->GetSkillSlot() == ViewedSlot) return Tab;
	if (PreviousWeaponButton && PreviousWeaponButton->IsVisible()) return PreviousWeaponButton;
	return const_cast<UMVWeaponSkillSelectionWindow*>(this);
}

void UMVWeaponSkillSelectionWindow::OnPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (!NewPawn || NewPawn != ViewedPlayer.Get())
	{
		DeactivateWidget();
	}
}

void UMVWeaponSkillSelectionWindow::OnTransitionChanged(EMVFieldTransitionPhase Phase)
{
	if (Phase != EMVFieldTransitionPhase::Idle)
	{
		DeactivateWidget();
	}
}

void UMVWeaponSkillSelectionWindow::OnPlayerActionStarted(FName TableName, FName RowName)
{
	DeactivateWidget();
}

void UMVWeaponSkillSelectionWindow::OnPlayerDamageApplied(float AppliedDamage, float PreviousHP, float CurrentHP,
	const FMVResolvedHitData& HitData)
{
	DeactivateWidget();
}

void UMVWeaponSkillSelectionWindow::ReleasePreview()
{
	if (ConfirmReleaseProcessor && FSlateApplication::IsInitialized())
		FSlateApplication::Get().UnregisterInputPreProcessor(ConfirmReleaseProcessor);
	ConfirmReleaseProcessor.Reset();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}
	if (auto* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimer);
	}
	for (FUIActionBindingHandle& Handle : ConfirmInputBindings)
	{
		RemoveActionBinding(Handle);
		Handle.Unregister();
	}
	ConfirmInputBindings.Reset();
	if (auto* HUD = SuppressedHUD.Get())
	{
		auto* Instance = GetGameInstance();
		auto* UI = Instance ? Instance->GetSubsystem<UMVUISubsystem>() : nullptr;
		if (UI && UI->GetMainHUD() == HUD)
		{
			HUD->SetVisibility(PreviousHUDVisibility);
		}
	}
	SuppressedHUD.Reset();
	if (AMVPlayerCharacter* Player = ViewedPlayer.Get())
	{
		Player->WeaponComponent->OnSkillSelectionChanged.Remove(SkillChangedHandle);
		SkillChangedHandle.Reset();
		Player->WeaponComponent->OnEquippedWeaponChanged.RemoveDynamic(this, &ThisClass::OnEquippedWeaponChanged);
		Player->WeaponComponent->OnOwnedWeaponsChanged.RemoveDynamic(this, &ThisClass::QueueRefresh);
		Player->WeaponComponent->OnPassiveOptionsChanged.RemoveDynamic(this, &ThisClass::QueueRefresh);
		Player->CombatComponent->OnActivePassiveChanged.RemoveDynamic(this, &ThisClass::QueueRefresh);
		Player->ActionComponent->OnActionStarted.RemoveDynamic(this, &ThisClass::OnPlayerActionStarted);
		Player->StatComponent->OnDamageApplied.RemoveDynamic(this, &ThisClass::OnPlayerDamageApplied);
		Player->StatComponent->OnDead.RemoveDynamic(this, &ThisClass::DeactivateWidget);
	}
	if (auto* Controller = GetOwningPlayer())
	{
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::OnPawnChanged);
	}
	if (auto* Transition = UMVFieldTransitionSubsystem::Get(this))
	{
		Transition->OnFieldTransitionPhaseChanged.RemoveDynamic(this, &ThisClass::OnTransitionChanged);
	}
	if (ApplyButton)
	{
		ApplyButton->OnClicked.RemoveDynamic(this, &ThisClass::ApplyPreviewedCandidate);
	}
	if (RetrySaveButton) RetrySaveButton->OnClicked.RemoveDynamic(this, &ThisClass::RetrySave);
	for (UMVSkillSlotTabButton* Tab : SlotButtons)
	{
		if (!Tab) continue;
		Tab->OnSlotChosen.RemoveAll(this);
		Tab->OnReceivedFocus.Unbind();
	}
	bCandidatesOpen = false;
	bConfirmHeld = false;
	SlotButtons.Reset();
	if (SlotTabs) SlotTabs->ClearChildren();
	ViewedPlayer.Reset();
	OwnedWeaponItems.Reset();
	ViewedItemTag = {};
	ViewedWeaponType = {};
	if (PreviousWeaponButton) PreviousWeaponButton->OnClicked.RemoveDynamic(this, &ThisClass::BrowsePreviousWeapon);
	if (NextWeaponButton) NextWeaponButton->OnClicked.RemoveDynamic(this, &ThisClass::BrowseNextWeapon);
	PreviewedEntry.Reset();
	if (CandidateList)
	{
		ResetCandidateEntries();
	}
	if (PreviewImage)
	{
		PreviewImage->SetBrushFromTexture(nullptr);
	}
}

void UMVWeaponSkillSelectionWindow::NativeOnDeactivated()
{
	ReleasePreview();
	Super::NativeOnDeactivated();
}

void UMVWeaponSkillSelectionWindow::NativeDestruct()
{
	ReleasePreview();
	Super::NativeDestruct();
}

#undef LOCTEXT_NAMESPACE
