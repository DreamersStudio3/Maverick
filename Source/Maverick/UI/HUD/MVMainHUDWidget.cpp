#include "UI/HUD/MVMainHUDWidget.h"
#include "UI/BossHUD/MVBossAttackTestWidget.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/Button.h"
#include "UI/HUD/MVBossDetailWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Character/PC/MVPlayerCharacter.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "GameFramework/Pawn.h"
#include "Character/PC/Consumable/MVPlayerConsumable.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/TextBlock.h"
#include "UI/HUD/MVBossHPBarWidget.h"
#include "UI/HUD/MVPlayerSkillHUDWidget.h"
#include "UI/HUD/MVPlayerStatusWidget.h"
#include "System/MVWorldStateSubsystem.h"
#include "UI/HUD/MVCurrencyStatusWidget.h"
#include "UI/World/MVLockOnPromptWidget.h"

void UMVMainHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	BuildNativeWidgetTree();
	EnsurePlayerSkillHUD();
	if (!IsDesignTime() && IsBossTestLevel())
	{
		EnsureBossDetails();
	}
	if (UCanvasPanel* RootCanvas = WidgetTree ? Cast<UCanvasPanel>(WidgetTree->RootWidget) : nullptr)
	{
		auto* LockOnPrompt = WidgetTree->ConstructWidget<UMVLockOnPromptWidget>(
			UMVLockOnPromptWidget::StaticClass(), TEXT("LockOnPrompt"));
		UCanvasPanelSlot* PromptSlot = RootCanvas->AddChildToCanvas(LockOnPrompt);
		PromptSlot->SetAlignment(FVector2D(0.5f, 1.0f));
		PromptSlot->SetAutoSize(true);
	}
	HideBossHPBar();
}

void UMVMainHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (!IsDesignTime())
	{
		if (!BoundBossStat.IsValid()) HideBossHPBar();
		if (IsBossTestLevel())
		{
			EnsureBossTestToggle();
		}
		else
		{
			HideBossTestWidgets();
		}
		BindWorldState();
		RefreshHUD();
	}
}

void UMVMainHUDWidget::NativeDestruct()
{
	UnbindWorldState();
	BindPlayerConsumable(nullptr);

	Super::NativeDestruct();
}

void UMVMainHUDWidget::RefreshHUD()
{
	APawn* OwningPawn = GetOwningPlayerPawn();
	if (PlayerStatus)
	{
		PlayerStatus->BindToStatComponent(OwningPawn ? OwningPawn->FindComponentByClass<UMVStatComponent>() : nullptr);
	}
	if (PlayerSkillHUD)
	{
		PlayerSkillHUD->BindToCombatComponent(
			OwningPawn ? OwningPawn->FindComponentByClass<UMVCombatComponent>() : nullptr);
	}

	AMVPlayerCharacter* PlayerCharacter = Cast<AMVPlayerCharacter>(OwningPawn);
	BindPlayerConsumable(PlayerCharacter ? PlayerCharacter->PlayerConsumable : nullptr);
	
	RefreshCurrencyHUD();
}

void UMVMainHUDWidget::InitBossStatus(FText BossName, float MaxHP)
{
	if (BossHPBar)
	{
		BoundBossStat.Reset();
		BossHPBar->InitializeBossBar(BossName, MaxHP);
	}
}

void UMVMainHUDWidget::BindBossStatus(UMVStatComponent* BossStatComponent, FText BossName)
{
	const APawn* OwningPawn = GetOwningPlayerPawn();
	if (BossStatComponent && BossStatComponent->GetOwner() == OwningPawn)
	{
		return;
	}

	if (BossHPBar)
	{
		if (BossDetails) BossDetails->SetBoss(BossStatComponent ? BossStatComponent->GetOwner() : nullptr);
		if (BossTestPanel) BossTestPanel->SetTestBoss(BossStatComponent ? Cast<AMVEnemy>(BossStatComponent->GetOwner()) : nullptr);
		BoundBossStat = BossStatComponent;
		BossHPBar->BindToStatComponent(BossStatComponent, BossName);
	}
}

void UMVMainHUDWidget::UpdateBossStatus(float CurrentHP, float MaxHP)
{
	if (BossHPBar && BossHPBar->IsBoundToStatComponent())
	{
		return;
	}

	if (BossHPBar)
	{
		BossHPBar->UpdateBossHP(CurrentHP, MaxHP);
	}
}

bool UMVMainHUDWidget::IsShowingBoss(const UMVStatComponent* Stat) const
{
	return Stat && BoundBossStat.Get() == Stat;
}

void UMVMainHUDWidget::HideBossHPBar()
{
	if (BossDetails) BossDetails->SetBoss(nullptr);
	if (BossTestPanel) BossTestPanel->SetTestBoss(nullptr);
	if (BossHPBar)
	{
		BoundBossStat.Reset();
		BossHPBar->ResetBossBar();
	}
}

bool UMVMainHUDWidget::TryShowMainBoss(UMVStatComponent* BossStatComponent, const FText& BossName)
{
	const UMVStatComponent* CurrentBoss = BoundBossStat.Get();
	if (CurrentBoss == BossStatComponent)
	{
		return CurrentBoss != nullptr;
	}
	if (CurrentBoss && !CurrentBoss->IsDead())
	{
		return false;
	}

	BindBossStatus(BossStatComponent, BossName);
	return BoundBossStat.Get() == BossStatComponent;
}

void UMVMainHUDWidget::HideBossHPBarFor(const UMVStatComponent* BossStatComponent)
{
	if (BossStatComponent && BoundBossStat.Get() == BossStatComponent)
	{
		HideBossHPBar();
	}
}

void UMVMainHUDWidget::BuildNativeWidgetTree()
{
	if (!WidgetTree || WidgetTree->RootWidget)
	{
		return;
	}

	UCanvasPanel* RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HUDRoot"));
	PlayerStatus = WidgetTree->ConstructWidget<UMVPlayerStatusWidget>(UMVPlayerStatusWidget::StaticClass(), TEXT("PlayerStatus"));
	WidgetTree->RootWidget = RootCanvas;

	if (UCanvasPanelSlot* PlayerStatusSlot = RootCanvas->AddChildToCanvas(PlayerStatus))
	{
		PlayerStatusSlot->SetAnchors(FAnchors(0.0f, 0.0f));
		PlayerStatusSlot->SetAlignment(FVector2D(0.0f, 0.0f));
		PlayerStatusSlot->SetAutoSize(true);
		PlayerStatusSlot->SetPosition(FVector2D(32.0f, 32.0f));
	}
}

void UMVMainHUDWidget::EnsurePlayerSkillHUD()
{
	if (!WidgetTree)
	{
		return;
	}

	UCanvasPanel* RootCanvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!RootCanvas)
	{
		return;
	}

	if (!PlayerSkillHUD)
	{
		PlayerSkillHUD = WidgetTree->ConstructWidget<UMVPlayerSkillHUDWidget>(
			UMVPlayerSkillHUDWidget::StaticClass(),
			TEXT("PlayerSkillHUD"));
		RootCanvas->AddChildToCanvas(PlayerSkillHUD);
	}
	if (UCanvasPanelSlot* SkillHUDSlot = Cast<UCanvasPanelSlot>(PlayerSkillHUD->Slot))
	{
		SkillHUDSlot->SetAnchors(FAnchors(1.0f, 1.0f));
		SkillHUDSlot->SetAlignment(FVector2D(1.0f, 1.0f));
		SkillHUDSlot->SetAutoSize(true);
		SkillHUDSlot->SetPosition(PlayerSkillHUDCanvasOffset);
	}
}

void UMVMainHUDWidget::BindPlayerConsumable(UMVPlayerConsumable* Consumable)
{
	if (BoundPlayerConsumable == Consumable)
	{
		RefreshHealingPotionCharges();
		return;
	}

	if (BoundPlayerConsumable)
	{
		BoundPlayerConsumable->OnHealingPotionStateChanged.RemoveDynamic(
			this,
			&UMVMainHUDWidget::HandleHealingPotionStateChanged);
	}

	BoundPlayerConsumable = Consumable;

	if (BoundPlayerConsumable)
	{
		BoundPlayerConsumable->OnHealingPotionStateChanged.AddUniqueDynamic(
			this,
			&UMVMainHUDWidget::HandleHealingPotionStateChanged);
	}

	RefreshHealingPotionCharges();
}

void UMVMainHUDWidget::RefreshHealingPotionCharges()
{
	if (PlayerStatus)
	{
		PlayerStatus->SetHealingPotionCharges(
			BoundPlayerConsumable ? BoundPlayerConsumable->GetHealingPotionState().CurrentCount : 0);
	}
}

void UMVMainHUDWidget::HandleHealingPotionStateChanged(const FMVHealingPotionRuntimeState& HealingPotionState)
{
	if (PlayerStatus)
	{
		PlayerStatus->SetHealingPotionCharges(HealingPotionState.CurrentCount);
	}
}

void UMVMainHUDWidget::BindWorldState()
{
	UnbindWorldState();

	UMVWorldStateSubsystem* State = UMVWorldStateSubsystem::Get(this);
	BoundWorldState = State;

	if (State)
	{
		State->OnPlayerProgressionChanged.AddUniqueDynamic(
			this,
			&UMVMainHUDWidget::HandlePlayerProgressionChanged);
	}
}

void UMVMainHUDWidget::UnbindWorldState()
{
	if (UMVWorldStateSubsystem* State = BoundWorldState.Get())
	{
		State->OnPlayerProgressionChanged.RemoveDynamic(
			this,
			&UMVMainHUDWidget::HandlePlayerProgressionChanged);
	}

	BoundWorldState.Reset();
}

void UMVMainHUDWidget::RefreshCurrencyHUD()
{
	if (!CurrencyStatus)
	{
		return;
	}

	const UMVWorldStateSubsystem* State = BoundWorldState.Get();

	CurrencyStatus->SetCurrency(State ? State->GetPlayerProgression().Currency : 0);
}

void UMVMainHUDWidget::HandlePlayerProgressionChanged(const FMVPlayerProgressionSaveData& PlayerProgression)
{
	if (CurrencyStatus)
	{
		CurrencyStatus->SetCurrency(PlayerProgression.Currency);
	}
}

void UMVMainHUDWidget::MarkBossPatrolComplete()
{
	if (Txt_Patrol)
	{
		Txt_Patrol->SetText(FText::FromString(TEXT("O")));
	}
}

void UMVMainHUDWidget::MarkBossPlayStarted()
{
	if (Txt_PlayInfo)
	{
		Txt_PlayInfo->SetText(FText::FromString(TEXT("O")));
	}
}

bool UMVMainHUDWidget::IsBossTestLevel() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// PIE 레벨 패키지 이름의 UEDPIE_N_ 접두사를 떼고 원본 레벨과 비교
	const FString LevelPackage = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
	return BossTestLevels.ContainsByPredicate([&LevelPackage](const TSoftObjectPtr<UWorld>& Level)
	{
		return Level.ToSoftObjectPath().GetLongPackageName() == LevelPackage;
	});
}

void UMVMainHUDWidget::HideBossTestWidgets()
{
	if (!WidgetTree)
	{
		return;
	}
	TArray<UWidget*> Widgets;
	WidgetTree->GetAllWidgets(Widgets);
	for (UWidget* Widget : Widgets)
	{
		if (auto* Panel = Cast<UMVBossAttackTestWidget>(Widget))
		{
			Panel->SetTestBoss(nullptr);
			// 시험 레벨과 같은 게임 마우스 캡처 적용. 숨긴 패널도 게임 입력 복귀는 허용
			Panel->SetUIMouseMode(false);
			Panel->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	// WBP_MainHUD 디자이너에 배치된 시험 안내·패트롤·추적 정보 묶음
	if (UWidget* TestInfo = GetWidgetFromName(TEXT("CanvasPanel_31")))
	{
		TestInfo->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UMVMainHUDWidget::EnsureBossDetails()
{
	if (BossDetails || !WidgetTree) return;
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!Canvas) return;
	BossDetails = WidgetTree->ConstructWidget<UMVBossDetailWidget>(UMVBossDetailWidget::StaticClass(), TEXT("BossDetails"));
	if (UCanvasPanelSlot* DetailSlot = Canvas->AddChildToCanvas(BossDetails))
	{
		DetailSlot->SetAnchors(FAnchors(1.f, 0.f));
		DetailSlot->SetAlignment(FVector2D(1.f, 0.f));
		DetailSlot->SetPosition(FVector2D(-24.f, 150.f));
		DetailSlot->SetAutoSize(true);
	}
}
void UMVMainHUDWidget::EnsureBossTestToggle()
{
	if (!WidgetTree || BossTestToggle) return;
	TArray<UWidget*> Widgets;
	WidgetTree->GetAllWidgets(Widgets);
	for (UWidget* Widget : Widgets)
	{
		if (auto* Panel = Cast<UMVBossAttackTestWidget>(Widget))
		{
			BossTestPanel = Panel;
			break;
		}
	}
	UCanvasPanel* Canvas = Cast<UCanvasPanel>(WidgetTree->RootWidget);
	if (!BossTestPanel || !Canvas) return;
	BossTestPanel->SetTestBoss(BoundBossStat.IsValid() ? Cast<AMVEnemy>(BoundBossStat->GetOwner()) : nullptr);
	BossTestPanel->SetVisibility(ESlateVisibility::Collapsed);
	BossTestPanel->SetUIMouseMode(false);
	BossTestToggle = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass(), TEXT("BossTestToggle"));
	BossTestToggle->SetBackgroundColor(FLinearColor(0.12f, 0.16f, 0.22f, 1.f));
	BossTestToggleLabel = WidgetTree->ConstructWidget<UTextBlock>();
	BossTestToggleLabel->SetText(FText::FromString(TEXT("보스 공격 테스트 열기")));
	BossTestToggle->SetContent(BossTestToggleLabel);
	BossTestToggle->OnClicked.AddUniqueDynamic(this, &ThisClass::ToggleBossTestPanel);
	if (auto* ButtonSlot = Canvas->AddChildToCanvas(BossTestToggle))
	{
		ButtonSlot->SetAnchors(FAnchors(1.f, 0.f));
		ButtonSlot->SetAlignment(FVector2D(1.f, 0.f));
		ButtonSlot->SetPosition(FVector2D(-24.f, 96.f));
		ButtonSlot->SetSize(FVector2D(220.f, 40.f));
		ButtonSlot->SetZOrder(100);
	}
}

void UMVMainHUDWidget::ToggleBossTestPanel()
{
	if (!BossTestPanel) return;
	const bool bOpen = BossTestPanel->GetVisibility() == ESlateVisibility::Collapsed;
	BossTestPanel->SetVisibility(bOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	BossTestPanel->SetUIMouseMode(bOpen);
	BossTestToggleLabel->SetText(FText::FromString(bOpen ? TEXT("보스 공격 테스트 닫기") : TEXT("보스 공격 테스트 열기")));
}