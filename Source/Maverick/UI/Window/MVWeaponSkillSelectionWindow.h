#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TimerManager.h"
#include "Struct/MVHitTypes.h"
#include "Struct/MVWeaponTypes.h"
#include "System/MVFieldTransitionSubsystem.h"
#include "UI/Base/MVCommonButtonBase.h"
#include "UI/Base/MVWindowBase.h"
#include "Components/Button.h"
#include "Weapon/Skill/MVSkillSelectionTypes.h"
#include "MVWeaponSkillSelectionWindow.generated.h"

class AMVPlayerCharacter;
class UButton;
class UImage;
class UScrollBox;
class UTextBlock;
class UTexture2D;
class UMVHUDWidgetBase;
class UCommonActionWidget;
class UVerticalBox;
class UUniformGridPanel;
class URichTextBlock;
class UBorder;
class UWidgetTree;
struct FMVSkillDataTableColumn;
struct FMVWeaponTableRow;

DECLARE_MULTICAST_DELEGATE_OneParam(FMVOnSkillTabChosen, EMVSkillSlot);

/** 슬롯 정의로 만든 탭 버튼. 선택과 그림 표시만 담당하며 게임 상태를 소유하지 않는다. */
UCLASS()
class MAVERICK_API UMVSkillSlotTabButton : public UButton
{
	GENERATED_BODY()
public:
	void InitializeSlot(UWidgetTree& Tree, const FMVSkillSlotDefinition& Definition, const FSlateFontInfo& Font);
	void SetSlotSelected(bool bSelected);
	void SetSlotIcon(const TSoftObjectPtr<UTexture2D>& Icon, UTexture2D* Fallback);
	void SetSlotDetails(const FText& Name, const FText& State, bool bShowDetails);
	EMVSkillSlot GetSkillSlot() const { return SkillSlotValue; }
	FMVOnSkillTabChosen OnSlotChosen;
private:
	UFUNCTION() void HandleClicked();
	EMVSkillSlot SkillSlotValue = EMVSkillSlot::NONE;
	UPROPERTY(Transient) TObjectPtr<UImage> IconImage;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SlotLabel;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> Details;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SkillState;
};

/** 후보의 그림·상태·장착 체크와 미리보기 테두리를 표시한다. 해제 항목도 같은 입력 경로를 사용한다. */
UCLASS(Abstract, Blueprintable)
class MAVERICK_API UMVPassiveCandidateEntryWidget : public UMVCommonButtonBase
{
	GENERATED_BODY()

public:
	void SetWeapon(const FMVWeaponTableRow& Weapon, bool bEquipped, UTexture2D* MissingArtwork);
	void SetCandidate(const FDataTableRowHandle& InHandle, const FMVSkillDataTableColumn& Data,
		const FText& State, bool bInCanApply, UTexture2D* MissingArtwork, bool bInSelected = false);
	void SetClearSelection(const FDataTableRowHandle& Selected);
	void SetPreviewed(bool bPreviewed);
	bool IsClearSelection() const { return bClearSelection; }
	bool CanApply() const { return bCanApply; }
	const FDataTableRowHandle& GetSkillRow() const { return SkillRow; }

private:
	bool bClearSelection = false;
	bool bCanApply = false;

	UPROPERTY(Transient)
	FDataTableRowHandle SkillRow;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CandidateName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> CandidateIcon;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> CandidateState;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PreviewMarker;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UBorder> CandidateRing;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> EquippedMarker;
};

/**
 * 보유 무기와 패시브·QWER 후보를 한 창에서 조회하고 선택·저장 재시도를 요청한다.
 * 활성화 시 플레이어 사건을 구독하고 창이 닫히면 행과 구독을 정리한다.
 * 개요에서 현재 선택을 보여 주고 칸을 열면 후보를 표시한다. 뒤로는 후보를 먼저 접는다.
 * 적용 성공은 개요로 복귀하고 거부는 후보에 남는다. 저장 재시도는 장착과 별도로 요청한다.
 * 확인 입력은 해제까지 한 번만 소비하며 창 종료 때 입력 상태와 구독을 정리한다.
 * 개요의 좌우는 무기 선택으로 이동하고, 후보판의 방향키는 현재 칸의 후보와 해제 안에 머문다.
 * 활성화 동안 메인 HUD를 숨기며 종료할 때 같은 HUD의 이전 표시 상태를 복구한다.
 * 위젯 Blueprint는 창·행의 배치와 대체 그림을 제공한다.
 */
UCLASS(Abstract, Blueprintable)
class MAVERICK_API UMVWeaponSkillSelectionWindow : public UMVWindowBase
{
	GENERATED_BODY()

public:
	UMVWeaponSkillSelectionWindow(const FObjectInitializer& ObjectInitializer);
	static bool CanOpenForPlayer(const APlayerController* Controller);
	UFUNCTION(BlueprintCallable, Category = "Maverick|UI|Skill Selection")
	void SelectSkillSlot(EMVSkillSlot InSkillSlot);
	UFUNCTION(BlueprintPure, Category = "Maverick|UI|Skill Selection")
	EMVSkillSlot GetViewedSkillSlot() const { return ViewedSlot; }

protected:
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& Geometry, float DeltaTime) override;
	virtual bool NativeOnHandleBackAction() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnKeyUp(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual UWidget* NativeGetDesiredFocusTarget() const override;

	UPROPERTY(EditDefaultsOnly, Category = "Maverick|UI|Weapon Passive")
	TSubclassOf<UMVPassiveCandidateEntryWidget> CandidateEntryClass;

	UPROPERTY(EditDefaultsOnly, Category = "Maverick|UI|Weapon Passive")
	TObjectPtr<UTexture2D> MissingArtwork;

private:
	friend class FMVSkillSelectionWidgetContractTest;
	FMVSkillSelectionContext MakeSelectionContext() const;
	void BuildSlotTabs();
	void RefreshSlotTabs();
	void BrowseSkillSlot(EMVSkillSlot InSkillSlot);
	void ShowOverview();
	void ShowSkillDetails(const FMVSkillDataTableColumn& Skill);
	void HandleSkillSelectionChanged(const FMVSkillSelectionContext& Scope);
	void ShowSelectionResult(const FMVSkillSelectionResult& Result);
	void FinishSelectionRequest(const FMVSkillSelectionResult& Result);
	void ShowSaveResult(EMVSkillSelectionSaveStatus Status);
	UFUNCTION() void RetrySave();
	void ReleasePreview();
	void BrowseWeapon(FGameplayTag ItemTag, bool bFocusSlot);
	UFUNCTION() void BrowsePreviousWeapon();
	UFUNCTION() void BrowseNextWeapon();
	void CycleWeapon(int32 Direction);
	void RebuildCandidates(bool bFocusCandidates = true);
	void AddEntry(UMVPassiveCandidateEntryWidget* Entry);
	void ResetCandidateEntries();
	bool IsCurrentCandidate(const UMVPassiveCandidateEntryWidget* Entry) const;
	void UpdateCandidateColumns(float Width);
	void SetDetailDescription(const FText& Text);
	void PreviewCandidate(UMVPassiveCandidateEntryWidget* Entry);
	void UpdateNavigation();
	void RegisterConfirmInput();
	void RefreshInputHints();
	void HandleConfirmInput(EInputEvent InputEvent);
	bool ConsumeConfirmPress(EInputEvent InputEvent);
	bool IsConfirmKey(FKey InKey) const;
	void SetRequestMessage(const FText& Message);

	UFUNCTION()
	void QueueRefresh();

	UFUNCTION()
	void ApplyPreviewedCandidate();

	UFUNCTION()
	void RefreshWeapons();

	UFUNCTION()
	void OnEquippedWeaponChanged(const FMVEquippedWeaponState& Weapon);

	UFUNCTION()
	void OnPawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void OnTransitionChanged(EMVFieldTransitionPhase Phase);

	UFUNCTION()
	void OnPlayerActionStarted(FName TableName, FName RowName);

	UFUNCTION()
	void OnPlayerDamageApplied(float AppliedDamage, float PreviousHP, float CurrentHP, const FMVResolvedHitData& HitData);

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> WeaponName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> PreviousWeaponButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> NextWeaponButton;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UScrollBox> CandidateList;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> CandidateContent;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UUniformGridPanel> CandidateGrid;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> PreviewName;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<URichTextBlock> PreviewDescription;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> PreviewImage;

	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ApplyButton;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> RequestMessage;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonActionWidget> ConfirmInputHint;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UCommonActionWidget> CancelInputHint;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CancelInputLabel;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UVerticalBox> SlotTabs;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> SharingScopeText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> CandidateHeading;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> InputGuide;
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UButton> RetrySaveButton;
	UPROPERTY(Transient) TArray<TObjectPtr<UMVSkillSlotTabButton>> SlotButtons;
	EMVSkillSlot ViewedSlot = EMVSkillSlot::PassiveSkill;
	FDelegateHandle SkillChangedHandle;
	EMVSkillSelectionSaveStatus LastSaveStatus = EMVSkillSelectionSaveStatus::NotRequested;

	TWeakObjectPtr<AMVPlayerCharacter> ViewedPlayer;
	TArray<FGameplayTag> OwnedWeaponItems;
	FGameplayTag ViewedItemTag;
	FGameplayTag ViewedWeaponType;
	TWeakObjectPtr<UMVPassiveCandidateEntryWidget> PreviewedEntry;
	UPROPERTY(Transient) TArray<TObjectPtr<UMVPassiveCandidateEntryWidget>> CandidateEntries;
	UPROPERTY(Transient) TObjectPtr<UMVPassiveCandidateEntryWidget> ClearEntry;
	int32 CandidateColumns = 3;
	TWeakObjectPtr<UMVHUDWidgetBase> SuppressedHUD;
	ESlateVisibility PreviousHUDVisibility = ESlateVisibility::Collapsed;
	TArray<FUIActionBindingHandle> ConfirmInputBindings;
	TSharedPtr<class IInputProcessor> ConfirmReleaseProcessor;
	FTimerHandle RefreshTimer;
	bool bApplyingSelection = false;
	bool bCandidatesOpen = false;
	bool bConfirmHeld = false;
};
