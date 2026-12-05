#include "UI/BossHUD/MVBossAttackTestWidget.h"

#include "AI/Controller/MVAIController.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Combat/Boss/Duelist/MVDuelistResonanceComponent.h"
#include "Components/Button.h"
#include "Components/MVActionComponent.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Blueprint/WidgetTree.h"
#include "Components/VerticalBox.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/CommonUIInputTypes.h"
#include "InputCoreTypes.h"
#include "UI/System/MVGameplayInputWidget.h"
#include "UObject/ConstructorHelpers.h"

UMVBossAttackTestWidget::UMVBossAttackTestWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{

}

void UMVBossAttackTestWidget::NativeConstruct()
{
	Super::NativeConstruct();
	BaseAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleBaseAttackClicked);
	QAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleQAttackClicked);
	WAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleWAttackClicked);
	if (EAttackButton) EAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleEAttackClicked);
	if (RAttackButton) RAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleRAttackClicked);
	PazeChangeAttackButton->OnClicked.AddUniqueDynamic(this, &ThisClass::HandlePazeChangeAttackClicked);
	for (UButton* Button : {BaseAttackButton.Get(), QAttackButton.Get(), WAttackButton.Get(), EAttackButton.Get(), RAttackButton.Get(), PazeChangeAttackButton.Get()})
	{
		if (Button) Button->IsFocusable = false;
	}
	if (APlayerController* Player = GetOwningPlayer())
	{
		bWasMouseCursorVisible = Player->bShowMouseCursor;
	}
	AttackTable = IsValid(TestBoss) ? TestBoss->BossTestAttackTable : nullptr;
	EnsureMouseInput();
	RebuildAttackButtons();
	RefreshButtons();
}

void UMVBossAttackTestWidget::NativeDestruct()
{
	BaseAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleBaseAttackClicked);
	QAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleQAttackClicked);
	WAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleWAttackClicked);
	if (EAttackButton) EAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleEAttackClicked);
	if (RAttackButton) RAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandleRAttackClicked);
	PazeChangeAttackButton->OnClicked.RemoveDynamic(this, &ThisClass::HandlePazeChangeAttackClicked);
	ReleaseManualControl();
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->SetShowMouseCursor(bWasMouseCursorVisible);
		if (!bWasMouseCursorVisible) Player->SetInputMode(FInputModeGameOnly());
	}
	Super::NativeDestruct();
}

void UMVBossAttackTestWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	AttackTable = IsValid(TestBoss) ? TestBoss->BossTestAttackTable : nullptr;
	if (CanControlMouseInput())
	{
		APlayerController* Player = GetOwningPlayer();
		if (Player->WasInputKeyJustPressed(EKeys::J)) SetUIMouseMode(true);
		else if (bUIMouseMode && Player->WasInputKeyJustPressed(EKeys::LeftMouseButton)) SetUIMouseMode(false);
	}
	EnsureMouseInput();
	RefreshButtons();
}

void UMVBossAttackTestWidget::SetTestBoss(AMVEnemy* InBoss)
{
	if (TestBoss == InBoss) return;
	ReleaseManualControl();
	TestBoss = InBoss;
	AttackTable = IsValid(InBoss) ? InBoss->BossTestAttackTable : nullptr;
	RebuildAttackButtons();
	EnsureMouseInput();
	RefreshButtons();
}

bool UMVBossAttackTestWidget::CanControlMouseInput(const bool bAllowHidden) const
{
	APlayerController* Player = GetOwningPlayer();
	if (!Player || (!bAllowHidden && !IsVisible())) return false;
	const AMVAIController* AI = IsValid(TestBoss) ? Cast<AMVAIController>(TestBoss->GetController()) : nullptr;
	if (AI && AI->bBossIntroBlocked) return false;
	if (const ULocalPlayer* LocalPlayer = Player->GetLocalPlayer())
	{
		if (const UCommonUIActionRouterBase* Router = LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>())
		{
			// 창 교체 중에는 기본 위젯이 잠시 메뉴 입력을 맡는다.
			if (Router->GetActiveInputMode() == ECommonInputMode::Menu) return false;
			const UCommonActivatableWidget* ActiveWidget = Router->GetLeafmostActivatableWidget();
			if (ActiveWidget && !ActiveWidget->IsA<UMVGameplayInputWidget>()) return false;
		}
	}
	return true;
}

void UMVBossAttackTestWidget::SetUIMouseMode(const bool bEnable)
{
	// HUD는 먼저 패널을 숨긴 뒤 호출하므로 명시적인 게임 입력 복귀는 숨김 상태에도 허용한다
	if (!CanControlMouseInput(!bEnable)) return;
	bUIMouseMode = bEnable;
	EnsureMouseInput(!bEnable);
}

void UMVBossAttackTestWidget::EnsureMouseInput(const bool bAllowHidden)
{
	if (!CanControlMouseInput(bAllowHidden)) return;
	APlayerController* Player = GetOwningPlayer();
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!bUIMouseMode)
	{
		if (!Player->bShowMouseCursor && Viewport && Viewport->GetMouseLockMode() == EMouseLockMode::LockAlways
			&& Viewport->GetMouseCaptureMode() == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown) return;
		Player->SetShowMouseCursor(false);
		FInputModeGameOnly InputMode;
		InputMode.SetConsumeCaptureMouseDown(false);
		Player->SetInputMode(InputMode);
		if (Viewport)
		{
			Viewport->SetMouseLockMode(EMouseLockMode::LockAlways);
			Viewport->SetMouseCaptureMode(EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown);
		}
		return;
	}
	if (Player->bShowMouseCursor && Viewport && Viewport->GetMouseLockMode() == EMouseLockMode::DoNotLock
		&& Viewport->GetMouseCaptureMode() == EMouseCaptureMode::CaptureDuringMouseDown) return;
	// CommonUI의 기본 게임 입력 복구 후에도 시험 패널의 후속 클릭 허용
	Player->SetShowMouseCursor(true);
	FInputModeGameAndUI InputMode;
	InputMode.SetHideCursorDuringCapture(false);
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Player->SetInputMode(InputMode);
	if (Viewport) Viewport->SetMouseCaptureMode(EMouseCaptureMode::CaptureDuringMouseDown);
}

AMVEnemy* UMVBossAttackTestWidget::ResolveBoss()
{
	return IsValid(TestBoss) ? TestBoss.Get() : nullptr;
}
bool UMVBossAttackTestWidget::CanStartTest() const
{
	const AMVAIController* AI = IsValid(TestBoss) ? Cast<AMVAIController>(TestBoss->GetController()) : nullptr;
	if (AI && AI->bBossIntroBlocked) return false;
	return IsValid(TestBoss) && TestBoss->StatComponent && !TestBoss->StatComponent->IsDead()
		&& TestBoss->CombatComponent && TestBoss->ActionComponent;
}

bool UMVBossAttackTestWidget::HasAttackRow(const FName RowName) const
{
	if (!AttackTable || !AttackTable->GetRowStruct()
		|| !AttackTable->GetRowStruct()->IsChildOf(FMVSkillDataTableColumn::StaticStruct())) return false;
	const auto* Row = AttackTable->FindRow<FMVSkillDataTableColumn>(RowName, TEXT("BossAttackTest"), false);
	return Row && Row->bEnabled && !Row->Montage.IsNull();
}

void UMVBossAttackTestWidget::StopCurrentTestAction()
{
	if (auto* Resonance = TestBoss->FindComponentByClass<UMVDuelistResonanceComponent>())
	{
		if (Resonance->IsResonanceActive()) Resonance->CancelResonance();
	}
	if (TestBoss->ActionComponent->IsActionRunning()) TestBoss->ActionComponent->CancelActiveAction(0.0f);
}

void UMVBossAttackTestWidget::RefreshButtons()
{
	for (UMVBossTestRowButton* Button : RowButtons) if (Button) Button->SetIsEnabled(CanStartTest() && HasAttackRow(Button->Row));
	const bool bReady = CanStartTest();
	if (BaseAttackButton) BaseAttackButton->SetIsEnabled(bReady && HasAttackRow(TEXT("BasicAttack1")));
	if (QAttackButton) QAttackButton->SetIsEnabled(bReady && HasAttackRow(TEXT("SkillQ")));
	if (WAttackButton) WAttackButton->SetIsEnabled(bReady && HasAttackRow(TEXT("SkillW")));
	if (EAttackButton) EAttackButton->SetIsEnabled(bReady && HasAttackRow(TEXT("SkillE")));
	if (RAttackButton) RAttackButton->SetIsEnabled(bReady && HasAttackRow(TEXT("SkillR")));
	if (PazeChangeAttackButton)
	{
		PazeChangeAttackButton->SetIsEnabled(bReady && TestBoss->FindComponentByClass<UMVDuelistResonanceComponent>() != nullptr);
	}
}

void UMVBossAttackTestWidget::AcquireManualControl()
{
	if (!bHasManualControl)
	{
		bHasManualControl = true;
		SavedAttackTarget = TestBoss->AttackTarget;
		ControlledAI = Cast<AMVAIController>(TestBoss->GetController());
		if (AMVAIController* AI = ControlledAI.Get())
		{
			SavedAITarget = AI->TargetActor;
			AI->OnBossCombatControlRequested.AddUObject(this, &ThisClass::ReleaseManualControl, false);
			ControlledTree = AI->FindComponentByClass<UStateTreeAIComponent>();
			if (UStateTreeAIComponent* Tree = ControlledTree.Get())
			{
				bWasTreeRunning = Tree->IsRunning();
				Tree->StopLogic(TEXT("Boss attack test buttons"));
			}
		}
	}
	if (APawn* Player = GetOwningPlayerPawn())
	{
		TestBoss->AttackTarget = Player;
		if (AMVAIController* AI = ControlledAI.Get())
		{
			AI->TargetActor = Player;
			AI->StopMovement();
		}
		TestBoss->SetActorRotation(TestBoss->GetTargetRotation());
	}
}

void UMVBossAttackTestWidget::ReleaseManualControl(const bool bRestoreAI)
{
	if (!bHasManualControl) return;
	if (IsValid(TestBoss))
	{
		if (UMVDuelistResonanceComponent* Resonance = TestBoss->FindComponentByClass<UMVDuelistResonanceComponent>()) Resonance->CancelResonance();
		if (TestBoss->ActionComponent) TestBoss->ActionComponent->CancelActiveAction();
		TestBoss->AttackTarget = SavedAttackTarget.Get();
	}
	if (AMVAIController* AI = ControlledAI.Get())
	{
		AI->TargetActor = SavedAITarget.Get();
		AI->OnBossCombatControlRequested.RemoveAll(this);
	}
	if (UStateTreeAIComponent* Tree = ControlledTree.Get(); bRestoreAI && Tree && bWasTreeRunning && IsValid(TestBoss)
		&& (!ControlledAI.IsValid() || !ControlledAI->bBossIntroBlocked)
		&& TestBoss->StatComponent && !TestBoss->StatComponent->IsDead()) Tree->StartLogic();
	ControlledAI.Reset();
	ControlledTree.Reset();
	SavedAttackTarget.Reset();
	SavedAITarget.Reset();
	bHasManualControl = false;
	bWasTreeRunning = false;
}

void UMVBossAttackTestWidget::ExecuteAttack(FName RowName)
{
	if (!ResolveBoss() || !CanStartTest() || !HasAttackRow(RowName)) return;
	AcquireManualControl();
	StopCurrentTestAction();
	FDataTableRowHandle Row;
	Row.DataTable = AttackTable;
	Row.RowName = RowName;
	TestBoss->CombatComponent->TryStartBossAttackTest(Row);
	RefreshButtons();
}

void UMVBossAttackTestWidget::HandleBaseAttackClicked() { ExecuteAttack(TEXT("BasicAttack1")); }
void UMVBossAttackTestWidget::HandleQAttackClicked() { ExecuteAttack(TEXT("SkillQ")); }
void UMVBossAttackTestWidget::HandleWAttackClicked() { ExecuteAttack(TEXT("SkillW")); }
void UMVBossAttackTestWidget::HandleEAttackClicked() { ExecuteAttack(TEXT("SkillE")); }
void UMVBossAttackTestWidget::HandleRAttackClicked() { ExecuteAttack(TEXT("SkillR")); }

void UMVBossAttackTestWidget::HandlePazeChangeAttackClicked()
{
	if (!ResolveBoss() || !CanStartTest()) return;
	UMVDuelistResonanceComponent* Resonance = TestBoss->FindComponentByClass<UMVDuelistResonanceComponent>();
	if (!Resonance) return;
	AcquireManualControl();
	StopCurrentTestAction();
	Resonance->StartResonanceForTest();
	RefreshButtons();
}

void UMVBossTestRowButton::ExecuteRow()
{
	if (TestPanel.IsValid()) TestPanel->ExecuteAttack(Row);
}

void UMVBossAttackTestWidget::RebuildAttackButtons()
{
	if (!WidgetTree) return;
	if (!AttackButtons)
	{
		auto* Container = Cast<UPanelWidget>(WidgetTree->RootWidget);
		if (!Container) return;
		AttackButtons = WidgetTree->ConstructWidget<UVerticalBox>();
		if (auto* CanvasSlot = Cast<UCanvasPanelSlot>(Container->AddChild(AttackButtons)))
		{
			CanvasSlot->SetPosition(FVector2D(24.f, 180.f));
			CanvasSlot->SetAutoSize(true);
		}
	}
	AttackButtons->ClearChildren();
	RowButtons.Reset();
	for (UButton* Old : {BaseAttackButton.Get(), QAttackButton.Get(), WAttackButton.Get(), EAttackButton.Get(), RAttackButton.Get()})
		if (Old) Old->SetVisibility(ESlateVisibility::Collapsed);
	if (!IsValid(TestBoss) || !AttackTable) return;
	TArray<FName> Names = AttackTable->GetRowNames();
	Names.Sort(FNameLexicalLess());
	for (FName Name : Names)
	{
		if (!HasAttackRow(Name)) continue;
		auto* Button = WidgetTree->ConstructWidget<UMVBossTestRowButton>();
		Button->TestPanel = this;
		Button->Row = Name;
		auto* Label = WidgetTree->ConstructWidget<UTextBlock>();
		Label->SetText(FText::FromName(Name));
		Button->SetContent(Label);
		Button->OnClicked.AddUniqueDynamic(Button, &UMVBossTestRowButton::ExecuteRow);
		AttackButtons->AddChild(Button);
		RowButtons.Add(Button);
	}
	RefreshButtons();
}
