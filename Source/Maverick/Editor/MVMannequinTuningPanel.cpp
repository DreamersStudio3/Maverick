#include "Editor/MVMannequinTuningPanel.h"
#if WITH_EDITOR
#include "AI/Controller/MVMannequinBossController.h"
#include "AI/Task/MVEnemyDodgeActionTask.h"
#include "Animation/AnimMontage.h"
#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinAttackRangeComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinStrafeComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinStatTuningComponent.h"
#include "Components/MVStatComponent.h"
#include "Editor.h"
#include "EditorUndoClient.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "Engine/DataTable.h"
#include "Engine/SCS_Node.h"
#include "Engine/SimpleConstructionScript.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "Framework/Docking/TabManager.h"
#include "Framework/Commands/GenericCommands.h"
#include "HAL/IConsoleManager.h"
#include "IDetailsView.h"
#include "IStructureDetailsView.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "PropertyEditorModule.h"
#include "ScopedTransaction.h"
#include "ToolMenus.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SExpandableArea.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

static const FName MannequinTuningTabId(TEXT("Maverick.MannequinTuning"));
static FDelegateHandle MannequinTuningMenuHandle;
static TUniquePtr<FAutoConsoleCommand> MannequinTuningOpenCommand;

/** 편집기 전용 통합 화면, 컴포넌트·테이블 원본 직접 편집. Undo·PIE 종료 시 뷰 재연결 */
class SMannequinTuningPanel final : public SCompoundWidget, public FEditorUndoClient
{
public:
	SLATE_BEGIN_ARGS(SMannequinTuningPanel) {} SLATE_END_ARGS()
	void Construct(const FArguments&)
	{
		Commands = MakeShared<FUICommandList>();
		Commands->MapAction(FGenericCommands::Get().Undo, FExecuteAction::CreateLambda([] { GEditor->UndoTransaction(); }),
			FCanExecuteAction::CreateLambda([] { return GEditor && !GEditor->PlayWorld; }));
		Commands->MapAction(FGenericCommands::Get().Redo, FExecuteAction::CreateLambda([] { GEditor->RedoTransaction(); }),
			FCanExecuteAction::CreateLambda([] { return GEditor && !GEditor->PlayWorld; }));
		GEditor->RegisterForUndo(this);
		FEditorDelegates::EndPIE.AddSP(this, &SMannequinTuningPanel::OnEndPIE);
		FCoreUObjectDelegates::OnObjectsReplaced.AddSP(this, &SMannequinTuningPanel::OnObjectsReplaced);
		ChildSlot
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(8)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(TEXT("BP 기본값")))
					.IsEnabled_Lambda([] { return GEditor && !GEditor->PlayWorld; })
					.OnClicked_Lambda([this] { bRuntime = false; Refresh(); return FReply::Handled(); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(TEXT("실행 중 보스")))
					.IsEnabled_Lambda([] { return GEditor && GEditor->PlayWorld; })
					.OnClicked_Lambda([this] { bRuntime = true; Refresh(); return FReply::Handled(); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(TEXT("기본값 저장")))
					.IsEnabled_Lambda([this] { return !bRuntime && GEditor && !GEditor->PlayWorld; })
					.OnClicked(this, &SMannequinTuningPanel::Save)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(TEXT("되돌리기")))
					.IsEnabled_Lambda([] { return GEditor && !GEditor->PlayWorld; })
					.OnClicked_Lambda([] { GEditor->UndoTransaction(); return FReply::Handled(); })]
				+ SHorizontalBox::Slot().AutoWidth().Padding(2)[SNew(SButton).Text(FText::FromString(TEXT("다시 실행")))
					.IsEnabled_Lambda([] { return GEditor && !GEditor->PlayWorld; })
					.OnClicked_Lambda([] { GEditor->RedoTransaction(); return FReply::Handled(); })]
			]
			+ SVerticalBox::Slot().AutoHeight().Padding(8, 0)[SAssignNew(Status, STextBlock).AutoWrapText(true)]
			+ SVerticalBox::Slot().AutoHeight().Padding(8)[SNew(SSearchBox).HintText(FText::FromString(TEXT("수치 이름 검색 (Chance, Distance, Play Rate...)")))
				.OnTextChanged_Lambda([this](const FText& Text)
				{
					Search = Text;
					for (auto& View : Views) View->SetSearchText(Text);
					for (auto& Area : Areas) Area.Key->SetExpanded(!Text.IsEmpty() || Area.Value);
				})]
			+ SVerticalBox::Slot().FillHeight(1)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Sections, SVerticalBox)
				.IsEnabled_Lambda([this] { return bRuntime || !GEditor->PlayWorld; })]]
		];
		Refresh();
	}
	virtual ~SMannequinTuningPanel() override
	{
		FEditorDelegates::EndPIE.RemoveAll(this);
		FCoreUObjectDelegates::OnObjectsReplaced.RemoveAll(this);
		if (GEditor) GEditor->UnregisterForUndo(this);
	}
	virtual void PostUndo(bool) override { LastSaveResult = FText::GetEmpty(); if (bRuntime && RuntimeBoss.IsValid()) RuntimeBoss->StatTuning->ApplySettings(); Refresh(); }
	virtual void PostRedo(bool) override { PostUndo(true); }
	virtual FReply OnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event) override
	{
		return Commands->ProcessCommandBindings(Event) ? FReply::Handled() : SCompoundWidget::OnKeyDown(Geometry, Event);
	}
private:
	void OnObjectsReplaced(const TMap<UObject*, UObject*>&) { QueueRefresh(); }
	void OnEndPIE(bool) { bRuntime = false; QueueRefresh(); }
	void QueueRefresh()
	{
		if (bRefreshQueued) return;
		bRefreshQueued = true;
		RegisterActiveTimer(0.f, FWidgetActiveTimerDelegate::CreateSP(this, &SMannequinTuningPanel::RefreshNextFrame));
	}
	EActiveTimerReturnType RefreshNextFrame(double, float)
	{
		bRefreshQueued = false; Refresh(); return EActiveTimerReturnType::Stop;
	}
	FDetailsViewArgs DetailArgs() const
	{
		FDetailsViewArgs Args;
		Args.bAllowSearch = false; Args.bShowOptions = false; Args.bShowScrollBar = false;
		Args.bUpdatesFromSelection = false; Args.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		Args.HostCommandList = Commands;
		return Args;
	}
	void AddSection(const FString& Title, const TSharedRef<SWidget>& Widget, bool bExpanded = true)
	{
		TSharedPtr<SExpandableArea> Area;
		Sections->AddSlot().AutoHeight().Padding(8, 3)
		[
			SAssignNew(Area, SExpandableArea).InitiallyCollapsed(Search.IsEmpty() && !bExpanded)
			.HeaderContent()[SNew(STextBlock).Text(FText::FromString(Title))]
			.BodyContent()[Widget]
		];
		Areas.Emplace(Area.ToSharedRef(), bExpanded);
	}
	void AddObject(const FString& Title, UObject* Object, std::initializer_list<FName> Properties)
	{
		if (!Object) return;
		auto& Editor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
		auto View = Editor.CreateDetailView(DetailArgs());
		TSet<FName> Allowed; for (FName Name : Properties) Allowed.Add(Name);
		View->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([Allowed](const FPropertyAndParent& Property)
		{
			if (Allowed.Contains(Property.Property.GetFName())) return true;
			for (const FProperty* Parent : Property.ParentProperties) if (Allowed.Contains(Parent->GetFName())) return true;
			return false;
		}));
		View->OnFinishedChangingProperties().AddSP(this, &SMannequinTuningPanel::ObjectChanged);
		View->SetObject(Object); View->SetSearchText(Search); View->SetRootExpansionStates(true, true);
		Views.Add(View);
		AddSection(Title, View);
	}
	void ObjectChanged(const FPropertyChangedEvent& Event)
	{
		if (bRuntime && RuntimeBoss.IsValid() && RuntimeBoss->StatTuning && Event.MemberProperty
			&& Event.MemberProperty->GetOwnerClass() == UMVMannequinStatTuningComponent::StaticClass()) RuntimeBoss->StatTuning->ApplySettings();
		if (bRuntime || !Blueprint.IsValid()) return;
		MarkEdited();
		if (Event.MemberProperty && Event.MemberProperty->GetOwnerClass() == AMVMannequinBossController::StaticClass()) bSensingDirty = true;
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint.Get());
	}
	void MarkEdited()
	{
		LastSaveResult = FText::GetEmpty();
		Status->SetText(FText::FromString(TEXT("수정됨 · 기본값 저장 필요")));
	}
	void AddTable(UDataTable* Table, const FString& Title)
	{
		if (!Table) return;
		Table->SetFlags(RF_Transactional);
		Tables.Emplace(Table);
		TArray<FName> Rows = Table->GetRowNames(); Rows.Sort(FNameLexicalLess());
		for (FName Row : Rows)
		{
			auto Args = DetailArgs();
			// 편집 버퍼를 확정할 때 원본을 먼저 기록해야 Undo에 변경 전 행이 보관된다
			auto Data = MakeShared<FStructOnScope>(Table->GetRowStruct());
			Table->GetRowStruct()->CopyScriptStruct(Data->GetStructMemory(), Table->FindRowUnchecked(Row));
			Data->SetPackage(Table->GetOutermost());
			auto& Editor = FModuleManager::LoadModuleChecked<FPropertyEditorModule>(TEXT("PropertyEditor"));
			auto View = Editor.CreateStructureDetailView(Args, FStructureDetailsViewArgs(), Data);
			View->GetOnFinishedChangingPropertiesDelegate().AddLambda([WeakTable = TWeakObjectPtr<UDataTable>(Table), Row, Data,
				WeakPanel = TWeakPtr<SMannequinTuningPanel>(SharedThis(this))](const FPropertyChangedEvent&)
			{
				UDataTable* Source = WeakTable.Get();
				uint8* Destination = Source ? Source->FindRowUnchecked(Row) : nullptr;
				if (!Destination || Source->GetRowStruct() != Data->GetStruct()) return;
				const FScopedTransaction Transaction(FText::FromString(TEXT("보스 공격 수치 변경")));
				Source->Modify();
				Source->GetRowStruct()->CopyScriptStruct(Destination, Data->GetStructMemory());
				Source->MarkPackageDirty();
				Source->HandleDataTableChanged(Row);
				if (auto Panel = WeakPanel.Pin()) Panel->MarkEdited();
			});
			View->GetDetailsView()->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateLambda([](const FPropertyAndParent& P)
			{
				static const TSet<FName> Allowed = {TEXT("Montage"),TEXT("PlayRate"),TEXT("DamageMultiplier"),TEXT("GroggyDamageMultiplier"),TEXT("CooldownDuration"),TEXT("bEnabled"),TEXT("bCanBeInterrupted"),TEXT("bLocksMovement")};
				return Allowed.Contains(P.Property.GetFName()) || !P.ParentProperties.IsEmpty();
			}));
			View->GetDetailsView()->SetSearchText(Search);
			AddSection(Title + TEXT(" / ") + Row.ToString(), View->GetWidget().ToSharedRef(), false);
			Views.Add(StaticCastSharedRef<IDetailsView>(View->GetDetailsView()->AsShared()));
			RowViews.Add(View);
		}
	}
	void Refresh()
	{
		Sections->ClearChildren(); Areas.Empty(); Views.Empty(); RowViews.Empty(); Tables.Empty();
		Blueprint.Reset(LoadObject<UBlueprint>(nullptr, TEXT("/Game/Characters/NPC/Boss/MannequinBoss/BP_MannequinBoss.BP_MannequinBoss")));
		AMVMannequinBoss* Boss = Blueprint.IsValid() && Blueprint->GeneratedClass ? Cast<AMVMannequinBoss>(Blueprint->GeneratedClass->GetDefaultObject()) : nullptr;
		if (bRuntime)
		{
			Boss = nullptr;
			if (GEditor->PlayWorld) for (TActorIterator<AMVMannequinBoss> It(GEditor->PlayWorld); It; ++It) { Boss = *It; break; }
		}
		if (!Boss) { Status->SetText(FText::FromString(TEXT("마네퀸 보스를 찾을 수 없습니다. MannequinBossLevel 또는 BP를 확인하세요."))); return; }
		RuntimeBoss = bRuntime ? Boss : nullptr;
		UMVDuelistApproachComponent* Approach = Boss->FindComponentByClass<UMVDuelistApproachComponent>();
		if (!bRuntime && Blueprint->SimpleConstructionScript)
			for (USCS_Node* Node : Blueprint->SimpleConstructionScript->GetAllNodes())
				if (auto* Component = Cast<UMVDuelistApproachComponent>(Node->GetActualComponentTemplate(CastChecked<UBlueprintGeneratedClass>(Blueprint->GeneratedClass)))) Approach = Component;
		Status->SetText(FText::FromString(bRuntime
			? FString::Printf(TEXT("실행 중 임시 조절: %s | 저장·Undo는 불가, 플레이 종료 시 복구. 공격 표 편집은 BP 기본값 화면에서 가능"), *Boss->GetName())
			: TEXT("BP 기본값: 변경 후 ‘기본값 저장’. 속도 cm/s · 거리 cm · 시간 초 · 확률 %. 대시 이동량은 루트 애니메이션 기준. 인지는 프로젝트 공통 설정")));
		if (!bRuntime && !LastSaveResult.IsEmpty()) Status->SetText(LastSaveResult);
		AddObject(TEXT("01 이동 속도·기본 전투"), Boss->StatTuning, {TEXT("WalkSpeed"),TEXT("RunSpeed"),TEXT("SprintSpeed"),TEXT("AttackPower"),TEXT("MaxHP")});
		AddObject(TEXT("02 걷기 경계 (밖: 걷기 / 안: 달리기)"), Boss->BossLocomotion, {TEXT("WalkDistance")});
		AddObject(TEXT("03 공격 사거리·접근 대시·방향 가중치"), Approach, {TEXT("AttackRange"),TEXT("ApproachChance"),TEXT("DashPlayRate"),TEXT("Cooldown"),TEXT("TurnRate"),TEXT("LeftWeight"),TEXT("RightWeight"),TEXT("ForwardWeight"),TEXT("DashForwardMontage"),TEXT("DashLeftMontage"),TEXT("DashRightMontage")});
		AddObject(TEXT("04 선회 (플레이어 주시)"), Boss->StrafeMovement, {TEXT("bEnabled"),TEXT("Chance"),TEXT("MinDistance"),TEXT("MaxDistance"),TEXT("DesiredDistance"),TEXT("MinDuration"),TEXT("MaxDuration"),TEXT("Cooldown"),TEXT("ClockwiseChance"),TEXT("LookAheadDistance"),TEXT("DistanceCorrectionRange"),TEXT("DistanceCorrectionWeight")});
		AddObject(TEXT("05 회피 (100% 확정, 회피 후 기본 확률 복구)"), Boss->DodgeChance, {TEXT("BaseDodgeChance"),TEXT("HitChanceIncrease"),TEXT("AttackNoticeRange"),TEXT("CurrentDodgeChance")});
		AddObject(TEXT("06 공격·걷기 원 표시"), Boss->AttackRangeDisplay, {TEXT("bShowAttackRange"),TEXT("bShowWalkRange"),TEXT("HeightOffset"),TEXT("LineThickness"),TEXT("OutsideColor"),TEXT("InsideColor"),TEXT("AttackingColor"),TEXT("WalkRangeColor")});
		AddObject(TEXT("07 인지 (해제 거리는 인지 거리 이상 권장)"), bRuntime ? Cast<UObject>(Boss->GetController()) : GetMutableDefault<AMVMannequinBossController>(), {TEXT("DetectionDistance"),TEXT("LoseDistance")});
		if (!bRuntime)
		{
			AddTable(Boss->BossTestAttackTable, TEXT("08 공격 수치·애니메이션"));
			AddTable(LoadObject<UDataTable>(nullptr, TEXT("/Game/Characters/NPC/Boss/MannequinBoss/DT_MannequinBossDodge.DT_MannequinBossDodge")), TEXT("09 후방 회피 애니메이션·속도"));
		}
	}
	FReply Save()
	{
		if (!Blueprint.IsValid() || bRuntime || GEditor->PlayWorld) return FReply::Handled();
		TArray<UPackage*> Packages;
		Packages.Add(Blueprint->GetOutermost()); for (auto& Table : Tables) Packages.AddUnique(Table->GetOutermost());
		// 회피 실행 표와 확률·루트 모션 감시가 같은 몽타주를 참조하도록 저장 시 연결한다
		if (auto* Boss = Cast<AMVMannequinBoss>(Blueprint->GeneratedClass->GetDefaultObject()))
			for (const auto& Table : Tables)
				if (Table->GetRowStruct() == FMVDodgeActionRow::StaticStruct())
					if (const auto* Row = Table->FindRow<FMVDodgeActionRow>(TEXT("BackStep"), TEXT("BossTuning")))
					{
						Boss->DodgeChance->Modify();
						Boss->DodgeChance->EvasionMontage = Cast<UAnimMontage>(Row->Montage.TryLoad());
						FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint.Get());
					}
		FKismetEditorUtilities::CompileBlueprint(Blueprint.Get());
		const bool bCompiled = Blueprint->Status != BS_Error;
		const bool bConfigSaved = !bSensingDirty || GetMutableDefault<AMVMannequinBossController>()->TryUpdateDefaultConfigFile();
		const bool bSaved = bCompiled && bConfigSaved && UEditorLoadingAndSavingUtils::SavePackages(Packages, true);
		if (bSaved) bSensingDirty = false;
		LastSaveResult = FText::FromString(bSaved ? TEXT("보스 BP·변경된 공격 표·인지 설정 저장 완료") : TEXT("저장 실패: 출력 로그와 파일 잠금을 확인하세요"));
		Refresh();
		return FReply::Handled();
	}
	TStrongObjectPtr<UBlueprint> Blueprint;
	TSharedPtr<FUICommandList> Commands;
	TWeakObjectPtr<AMVMannequinBoss> RuntimeBoss;
	TArray<TPair<TSharedRef<SExpandableArea>, bool>> Areas;
	TArray<TStrongObjectPtr<UDataTable>> Tables;
	TArray<TSharedRef<IDetailsView>> Views;
	TArray<TSharedRef<IStructureDetailsView>> RowViews;
	TSharedPtr<SVerticalBox> Sections;
	TSharedPtr<STextBlock> Status;
	FText Search;
	FText LastSaveResult;
	bool bRuntime = false;
	bool bSensingDirty = false;
	bool bRefreshQueued = false;
};

void MVMannequinTuningPanel::Register()
{
	if (IsRunningCommandlet()) return;
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(MannequinTuningTabId, FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
	{
		return SNew(SDockTab).TabRole(ETabRole::NomadTab)[SNew(SMannequinTuningPanel)];
	})).SetDisplayName(FText::FromString(TEXT("마네퀸 보스 설정"))).SetMenuType(ETabSpawnerMenuType::Hidden);
	MannequinTuningOpenCommand = MakeUnique<FAutoConsoleCommand>(TEXT("MV.BossTuning"), TEXT("마네퀸 보스 설정 창 열기"),
		FConsoleCommandDelegate::CreateLambda([] { FGlobalTabmanager::Get()->TryInvokeTab(MannequinTuningTabId); }));
	MannequinTuningMenuHandle = UToolMenus::RegisterStartupCallback(FSimpleMulticastDelegate::FDelegate::CreateLambda([]
	{
		FToolMenuOwnerScoped Owner(MannequinTuningTabId);
		auto* Menu = UToolMenus::Get()->ExtendMenu(TEXT("LevelEditor.MainMenu.Tools"));
		Menu->FindOrAddSection(TEXT("Maverick")).AddMenuEntry(TEXT("MannequinTuning"), FText::FromString(TEXT("마네퀸 보스 설정")),
			FText::FromString(TEXT("이동·대시·선회·회피·공격 수치 통합 조절")), FSlateIcon(), FUIAction(FExecuteAction::CreateLambda([] { FGlobalTabmanager::Get()->TryInvokeTab(MannequinTuningTabId); })));
	}));
}

void MVMannequinTuningPanel::Unregister()
{
	if (IsRunningCommandlet()) return;
	MannequinTuningOpenCommand.Reset();
	UToolMenus::UnRegisterStartupCallback(MannequinTuningMenuHandle);
	if (auto Tab = FGlobalTabmanager::Get()->FindExistingLiveTab(MannequinTuningTabId)) Tab->RequestCloseTab();
	FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(MannequinTuningTabId);
	if (UToolMenus::IsToolMenuUIEnabled()) UToolMenus::UnregisterOwner(MannequinTuningTabId);
}
#endif
