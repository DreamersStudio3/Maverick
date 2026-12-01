#include "Editor/MaverickBossStateTreeCommandlet.h"

#include "AI/AITask/FMVBossExecuteAttackTask.h"
#include "AI/AITask/MVBossSelectAttackTask.h"
#include "AI/AITask/MVDuelistResonanceTask.h"
#include "AI/AITask/MVDuelistApproachTask.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Duelist/MVDuelistDodgeChanceComponent.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "AI/Controller/MVAIController.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "AssetToolsModule.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeEditingSubsystem.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeState.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"
#include "Components/StateTreeAIComponent.h"
#include "Combat/Boss/TutorialBoss/MVTutorialBossBasicAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Animation/NotifyStates/MVAnimNotifyState_Ability.h"
#include "AssetRegistry/AssetRegistryModule.h"

namespace
{
bool MVDuelistResonanceConfigureStateTree()
{
	UStateTree* Tree = LoadObject<UStateTree>(nullptr, TEXT("/Game/Characters/NPC/Boss/DuelistComplete/ST_DuelistBoss_Attack.ST_DuelistBoss_Attack"));
	FObjectProperty* EditorDataProperty = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	UStateTreeEditorData* Data = Tree && EditorDataProperty
		? Cast<UStateTreeEditorData>(EditorDataProperty->GetObjectPropertyValue_InContainer(Tree)) : nullptr;
	if (!Data || Data->SubTrees.IsEmpty() || Data->SubTrees[0]->Children.IsEmpty()) return false;
	UStateTreeState* BossAttack = Data->SubTrees[0]->Children[0];
	FMVBossSelectAttackTaskInstanceData* SelectorData = nullptr;
	for (FStateTreeEditorNode& Node : BossAttack->Tasks)
		if (Node.Node.GetScriptStruct() == FMVBossSelectAttackTask::StaticStruct())
			SelectorData = Node.Instance.GetMutablePtr<FMVBossSelectAttackTaskInstanceData>();
	if (!SelectorData) return false;
	Tree->Modify();
	BossAttack->Modify();
	// 전용 Task로 대체된 이전 몽타주 상태 정리, 선택 배열의 명시적인 연결 보존
	TArray<FGuid> RetiredStates;
	BossAttack->Children.RemoveAll([SelectorData, &RetiredStates](const UStateTreeState* Child)
	{
		const bool bRetire = Child->Name == TEXT("Resonance") && !SelectorData->Choices.ContainsByPredicate([Child](const FMVBossAttackChoice& Choice)
		{
			return Choice.AttackState.ID == Child->ID;
		});
		if (bRetire) RetiredStates.Add(Child->ID);
		return bRetire;
	});
	for (UStateTreeState* Child : BossAttack->Children)
		for (FStateTreeTransition& Transition : Child->Transitions)
			if (RetiredStates.Contains(Transition.State.ID))
				Transition.State = FStateTreeStateLink(EStateTreeTransitionType::Succeeded);
		else if (Transition.State.Name == TEXT("Search"))
			Transition.State = FStateTreeStateLink(EStateTreeTransitionType::Failed);
	Data->RemoveInvalidBindings();
	UStateTreeState* Resonance = nullptr;
	for (UStateTreeState* Child : BossAttack->Children)
		if (Child->Name == TEXT("Resonanace")) Resonance = Child;
	if (!Resonance) Resonance = &BossAttack->AddChildState(TEXT("Resonanace"));
	Resonance->Modify();
	bool bHasTask = false;
	for (const FStateTreeEditorNode& Node : Resonance->Tasks)
		bHasTask |= Node.Node.GetScriptStruct() == FMVDuelistResonanceTask::StaticStruct();
	if (!bHasTask) Resonance->AddTask<FMVDuelistResonanceTask>().GetNode().Name = TEXT("Resonanace");
	SelectorData->ResonanceState = Resonance->GetLinkToState();
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return false;
	FString Filename;
	if (!FPackageName::TryConvertLongPackageNameToFilename(Tree->GetOutermost()->GetName(), Filename, FPackageName::GetAssetPackageExtension())) return false;
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	Args.Error = GError;
	const bool bSaved = UPackage::SavePackage(Tree->GetOutermost(), Tree, *Filename, Args);
	UE_LOG(LogTemp, Display, TEXT("[ResonanceSetup] Compiled=%d Saved=%d Choices=%d Asset=%s"), Tree->IsReadyToRun(), bSaved, SelectorData->Choices.Num(), *Tree->GetPathName());
	return bSaved;
}

bool BossBasicAttackSaveAsset(UObject* Asset)
{
	FString Filename;
	UPackage* Package = Asset->GetOutermost();
	if (!FPackageName::TryConvertLongPackageNameToFilename(Package->GetName(), Filename, FPackageName::GetAssetPackageExtension()))
	{
		return false;
	}
	Asset->MarkPackageDirty();
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	Args.Error = GError;
	return UPackage::SavePackage(Package, Asset, *Filename, Args);
}

bool MVDuelistConfigureApproach()
{
	const FString Root = TEXT("/Game/Characters/NPC/Boss/DuelistComplete/");
	UStateTree* Tree = LoadObject<UStateTree>(nullptr, *(Root + TEXT("ST_DuelistBossAIStateTree.ST_DuelistBossAIStateTree")));
	UBlueprint* BP = LoadObject<UBlueprint>(nullptr, *(Root + TEXT("BP_Duelist.BP_Duelist")));
	const FObjectProperty* Prop = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	auto* Data = Tree && Prop ? Cast<UStateTreeEditorData>(Prop->GetObjectPropertyValue_InContainer(Tree)) : nullptr;
	if (!BP || !BP->SimpleConstructionScript || !Data || Data->SubTrees.IsEmpty()) return false;
	auto FindChild = [](UStateTreeState* Parent, FName Name) -> UStateTreeState*
	{
		if (Parent)
			for (UStateTreeState* Child : Parent->Children)
				if (Child && Child->Name == Name) return Child;
		return nullptr;
	};
	UStateTreeState* Alive = FindChild(Data->SubTrees[0], TEXT("Alive"));
	UStateTreeState* Chase = FindChild(Alive, TEXT("Chase"));
	UStateTreeState* Attack = FindChild(Alive, TEXT("Attack"));
	UStateTreeState* Search = FindChild(Alive, TEXT("Search"));
	if (!Chase || !Attack || !Search) return false;
	// 명령줄 편집기에서는 연결 트리의 스키마를 상위 트리보다 먼저 준비한다.
	for (UStateTreeState* Linked : {Search, Attack})
	{
		UStateTree* SubTree = Linked->LinkedAsset;
		if (!SubTree) return false;
		if (SubTree->IsReadyToRun()) continue;
		UStateTreeEditingSubsystem::ValidateStateTree(SubTree);
		FStateTreeCompilerLog SubLog;
		if (!UStateTreeEditingSubsystem::CompileStateTree(SubTree, SubLog)) return false;
	}
	UStateTreeState* Evasion = FindChild(Data->SubTrees[0], TEXT("Evasion"));
	if (!Evasion) return false;
	Evasion->TasksCompletion = EStateTreeTaskCompletionType::All;
	if (!Evasion->Tasks.ContainsByPredicate([](const FStateTreeEditorNode& Node)
		{ return Node.Node.GetScriptStruct() == FMVDuelistWaitForEvasion::StaticStruct(); }))
		Evasion->AddTask<FMVDuelistWaitForEvasion>();
	if (!FindChild(Alive, TEXT("ApproachDash")))
	{
		UStateTreeState& Dash = Alive->AddChildState(TEXT("ApproachDash"));
		Dash.AddEnterCondition<FMVDuelistCanApproach>();
		Dash.AddTask<FMVDuelistApproachTask>();
		Chase->AddTransition(EStateTreeTransitionTrigger::OnTick, EStateTreeTransitionType::GotoState, &Dash);
		Dash.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, Attack);
		Dash.AddTransition(EStateTreeTransitionTrigger::OnStateFailed, EStateTreeTransitionType::GotoState, Chase);
	}
	UStateTreeState* Dash = FindChild(Alive, TEXT("ApproachDash"));
	UStateTreeState* FollowUp = FindChild(Alive, TEXT("DashFollowUp"));
	if (!FollowUp)
	{
		UDataTable* Table = LoadObject<UDataTable>(nullptr, *(Root + TEXT("DT_DuelistBossCombatAttack.DT_DuelistBossCombatAttack")));
		if (!Table || !Table->FindRow<FMVSkillDataTableColumn>(TEXT("BasicAttack1"), TEXT("DashFollowUp"))) return false;
		FollowUp = &Alive->AddChildState(TEXT("DashFollowUp"));
		auto& Task = FollowUp->AddTask<FMVBossExecuteAttackTask>().GetInstanceData();
		Task.AttackRow.DataTable = Table;
		Task.AttackRow.RowName = TEXT("BasicAttack1");
		Task.AttackRange = 0.f;
		Task.bDashFollowUp = true;
		FollowUp->AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, Chase);
	}
	for (auto& Link : Dash->Transitions)
		if (Link.Trigger == EStateTreeTransitionTrigger::OnStateSucceeded) Link.State = FollowUp->GetLinkToState();
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log) || !Tree->IsReadyToRun()) return false;
	USimpleConstructionScript* SCS = BP->SimpleConstructionScript;
	if (!SCS->GetAllNodes().ContainsByPredicate([](const USCS_Node* Node)
		{ return Node && Node->ComponentClass == UMVDuelistApproachComponent::StaticClass(); }))
	{
		SCS->AddNode(SCS->CreateNode(UMVDuelistApproachComponent::StaticClass(), TEXT("ApproachDash")));
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (BP->Status == BS_Error || !BossBasicAttackSaveAsset(BP)) return false;
	}
	return BossBasicAttackSaveAsset(Tree);
}

bool MVDuelistExtractApproach()
{
	const FString Folder = TEXT("/Game/Characters/NPC/Boss/DuelistComplete/");
	UStateTree* Main = LoadObject<UStateTree>(nullptr, *(Folder + TEXT("ST_DuelistBossAIStateTree.ST_DuelistBossAIStateTree")));
	const FObjectProperty* Prop = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	auto GetData = [Prop](UStateTree* Tree) { return Tree && Prop ? Cast<UStateTreeEditorData>(Prop->GetObjectPropertyValue_InContainer(Tree)) : nullptr; };
	auto Find = [](UStateTreeState* Parent, FName Name) -> UStateTreeState*
	{
		if (Parent) for (UStateTreeState* Child : Parent->Children) if (Child && Child->Name == Name) return Child;
		return nullptr;
	};
	auto* Data = GetData(Main);
	if (!Data || Data->SubTrees.IsEmpty()) return false;
	auto* Alive = Find(Data->SubTrees[0], TEXT("Alive"));
	if (!Alive) return false;
	if (Find(Alive, TEXT("Approach"))) return true;
	auto* Chase = Find(Alive, TEXT("Chase"));
	auto* Dash = Find(Alive, TEXT("ApproachDash"));
	auto* Follow = Find(Alive, TEXT("DashFollowUp"));
	if (!Chase || !Dash || !Follow) return false;
	for (UStateTreeState* State : Alive->Children)
	{
		if (!State || !State->LinkedAsset) continue;
		UStateTreeEditingSubsystem::ValidateStateTree(State->LinkedAsset);
		FStateTreeCompilerLog Log;
		if (!UStateTreeEditingSubsystem::CompileStateTree(State->LinkedAsset, Log)) return false;
	}
	UPackage* Package = CreatePackage(*(Folder + TEXT("ST_Duelist_Approach")));
	auto* Linked = DuplicateObject<UStateTree>(Main, Package, TEXT("ST_Duelist_Approach"));
	Linked->SetFlags(RF_Public | RF_Standalone);
	auto* LinkedData = GetData(Linked);
	UStateTreeState* LinkedRoot = LinkedData->SubTrees[0];
	auto* LinkedAlive = Find(LinkedRoot, TEXT("Alive"));
	auto* LinkedChase = Find(LinkedAlive, TEXT("Chase"));
	auto* LinkedDash = Find(LinkedAlive, TEXT("ApproachDash"));
	auto* LinkedFollow = Find(LinkedAlive, TEXT("DashFollowUp"));
	LinkedRoot->Children = {LinkedAlive};
	LinkedRoot->Transitions.Reset();
	LinkedAlive->Children = {LinkedChase, LinkedDash, LinkedFollow};
	LinkedAlive->Transitions.Reset();
	LinkedRoot->EnterConditions.Reset();
	LinkedAlive->EnterConditions.Reset();
	for (auto& Transition : LinkedChase->Transitions)
		if (Transition.State.Name == TEXT("Attack"))
			Transition.State = FStateTreeStateLink(EStateTreeTransitionType::Succeeded);
		else if (Transition.State.Name == TEXT("Search"))
			Transition.State = FStateTreeStateLink(EStateTreeTransitionType::Failed);
	LinkedFollow->Transitions.Reset();
	LinkedFollow->AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::Succeeded);
	// 기존 컨텍스트 생성 작업과 바인딩을 보존한다.
	UStateTreeEditingSubsystem::ValidateStateTree(Linked);
	FStateTreeCompilerLog LinkedLog;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Linked, LinkedLog)) return false;
	Alive->Children.Remove(Dash);
	Alive->Children.Remove(Follow);
	Chase->Name = TEXT("Approach");
	Chase->Tasks.Reset();
	Chase->Type = EStateTreeStateType::LinkedAsset;
	Chase->LinkedAsset = Linked;
	Chase->Transitions.RemoveAll([](const FStateTreeTransition& Transition)
		{ return Transition.State.Name == TEXT("ApproachDash"); });
	UStateTreeEditingSubsystem::ValidateStateTree(Main);
	FStateTreeCompilerLog MainLog;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Main, MainLog)) return false;
	FAssetRegistryModule::AssetCreated(Linked);
	return BossBasicAttackSaveAsset(Linked) && BossBasicAttackSaveAsset(Main);
}
bool BossBasicAttackConfigure(bool bVerifyOnly)
{
	UDataTable* Selection = LoadObject<UDataTable>(nullptr,
		TEXT("/Game/Characters/NPC/Boss/TutorialBoss/DT_NewDataTable.DT_NewDataTable"));
	FMVTutorialBossSkillRow* Selected = Selection && Selection->GetRowStruct() == FMVTutorialBossSkillRow::StaticStruct()
		? Selection->FindRow<FMVTutorialBossSkillRow>(TEXT("BasicAttack1"), TEXT("BossBasicAttackConfigure")) : nullptr;
	if (!Selected) return false;
	UAnimMontage* Montage = Selected->Montage.LoadSynchronous();
	int32 NotifyCount = 0;
	if (Montage)
	{
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (const UMVAnimNotifyState_Ability* Notify = Cast<UMVAnimNotifyState_Ability>(Event.NotifyStateClass))
			{
				if (Notify->AbilityClass && !UMVTutorialBossBasicAttackAbility::StaticClass()->IsChildOf(Notify->AbilityClass)) return false;
				++NotifyCount;
			}
		}
	}
	if (!Montage || NotifyCount == 0) return false;
	const FString PackageName = TEXT("/Game/Characters/NPC/Boss/TutorialBoss/DT_TutorialBossCombatAttack");
	UDataTable* Combat = LoadObject<UDataTable>(nullptr, *(PackageName + TEXT(".DT_TutorialBossCombatAttack")), nullptr, LOAD_NoWarn);
	if (bVerifyOnly)
	{
		const FMVSkillDataTableColumn* Row = Combat && Combat->GetRowStruct() == FMVSkillDataTableColumn::StaticStruct()
			? Combat->FindRow<FMVSkillDataTableColumn>(TEXT("BasicAttack1"), TEXT("VerifyBasicAttack")) : nullptr;
		const bool bValid = Row && Row->AbilityReference == UMVTutorialBossBasicAttackAbility::StaticClass()
			&& Row->Montage == Selected->Montage.ToSoftObjectPath()
			&& Selected->CombatAttackRow.DataTable == Combat && Selected->CombatAttackRow.RowName == TEXT("BasicAttack1");
		UE_LOG(LogTemp, Display, TEXT("[BossBasicSetup] Verify=%s NotifyWindows=%d SelectionRows=%d"),
			bValid ? TEXT("PASS") : TEXT("FAIL"), NotifyCount, Selection->GetRowNames().Num());
		return bValid;
	}
	if (!Combat)
	{
		Combat = NewObject<UDataTable>(CreatePackage(*PackageName), TEXT("DT_TutorialBossCombatAttack"), RF_Public | RF_Standalone);
		Combat->RowStruct = FMVSkillDataTableColumn::StaticStruct();
		FAssetRegistryModule::AssetCreated(Combat);
	}
	if (Combat->GetRowStruct() != FMVSkillDataTableColumn::StaticStruct()) return false;
	FMVSkillDataTableColumn Row;
	Row.Montage = Selected->Montage.ToSoftObjectPath();
	Row.DefaultStartSection = Selected->StartSection;
	Row.PlayRate = Selected->PlayRate;
	Row.AbilityReference = UMVTutorialBossBasicAttackAbility::StaticClass();
	Row.bLocksMovement = true;
	Row.bCanBeInterrupted = false;
	Combat->AddRow(TEXT("BasicAttack1"), Row);
	if (!BossBasicAttackSaveAsset(Combat)) return false;
	Selected->CombatAttackRow.DataTable = Combat;
	Selected->CombatAttackRow.RowName = TEXT("BasicAttack1");
	if (!BossBasicAttackSaveAsset(Selection)) return false;
	UE_LOG(LogTemp, Display, TEXT("[BossBasicSetup] Saved BasicAttack1 Ability=%s Montage=%s NotifyWindows=%d; other selection rows preserved"),
		*Row.AbilityReference->GetName(), *GetNameSafe(Montage), NotifyCount);
	return true;
}

bool BossBasicAttackInspectStateTree(bool bFixRow = false)
{
	UStateTree* Tree = LoadObject<UStateTree>(nullptr,
		TEXT("/Game/Characters/NPC/Boss/TutorialBoss/ST_TutorialBoss_Attack.ST_TutorialBoss_Attack"));
	const FObjectProperty* Property = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	UStateTreeEditorData* Data = Tree && Property
		? Cast<UStateTreeEditorData>(Property->GetObjectPropertyValue_InContainer(Tree)) : nullptr;
	if (!Data) return false;
	bool bFound = false;
	bool bChanged = false;
	TFunction<void(UStateTreeState*)> Inspect = [&](UStateTreeState* State)
	{
		for (FStateTreeEditorNode& Node : State->Tasks)
		{
			if (FMVBossExecuteAttackTaskInstanceData* Instance = Node.Instance.GetMutablePtr<FMVBossExecuteAttackTaskInstanceData>())
			{
				UE_LOG(LogTemp, Display, TEXT("[BossBasicSetup] State=%s AttackTable=%s Row=%s"),
					*State->Name.ToString(), *GetNameSafe(Instance->AttackRow.DataTable), *Instance->AttackRow.RowName.ToString());
				if (State->Name == TEXT("BasicAttack1") && Instance->AttackRow.DataTable
					&& Instance->AttackRow.DataTable->GetName() == TEXT("DT_NewDataTable"))
				{
					if (bFixRow && Instance->AttackRow.RowName != TEXT("BasicAttack1"))
					{
						Tree->Modify();
						State->Modify();
						Instance->AttackRow.RowName = TEXT("BasicAttack1");
						bChanged = true;
					}
					bFound = Instance->AttackRow.RowName == TEXT("BasicAttack1");
				}
			}
		}
		for (UStateTreeState* Child : State->Children) if (Child) Inspect(Child);
	};
	for (UStateTreeState* Root : Data->SubTrees) if (Root) Inspect(Root);
	if (bChanged)
	{
		FStateTreeCompilerLog Log;
		if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log) || !BossBasicAttackSaveAsset(Tree)) return false;
		UE_LOG(LogTemp, Display, TEXT("[BossBasicSetup] BasicAttack1 state row corrected; other tasks and transitions preserved"));
	}
	return bFound;
}

void BossSelectAttackDumpState(UStateTreeState* State)
{
	UE_LOG(LogTemp, Display, TEXT("[BossSelectSetup] State=%s Tasks=%d Selection=%d"),
		*State->Name.ToString(), State->Tasks.Num(), static_cast<int32>(State->SelectionBehavior));
	for (const FStateTreeTransition& Transition : State->Transitions)
	{
		UE_LOG(LogTemp, Display, TEXT("[BossSelectSetup] Transition=%s -> %s Type=%d Trigger=%d"),
			*State->Name.ToString(), *Transition.State.Name.ToString(),
			static_cast<int32>(Transition.State.LinkType), static_cast<int32>(Transition.Trigger));
	}
	for (UStateTreeState* Child : State->Children)
	{
		if (Child) BossSelectAttackDumpState(Child);
	}
}

bool BossSelectAttackConfigure()
{
	UStateTree* Tree = LoadObject<UStateTree>(nullptr,
		TEXT("/Game/Characters/NPC/Boss/TutorialBoss/ST_TutorialBoss_Attack.ST_TutorialBoss_Attack"));
	FObjectProperty* Property = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	UStateTreeEditorData* Data = Tree && Property
		? Cast<UStateTreeEditorData>(Property->GetObjectPropertyValue_InContainer(Tree)) : nullptr;
	if (!Data) return false;
	UStateTreeState* BossAttack = nullptr;
	TFunction<void(UStateTreeState*)> FindState = [&](UStateTreeState* State)
	{
		if (State->Name == TEXT("BossAttack")) BossAttack = State;
		for (UStateTreeState* Child : State->Children) if (Child) FindState(Child);
	};
	for (UStateTreeState* Root : Data->SubTrees)
	{
		BossSelectAttackDumpState(Root);
		FindState(Root);
	}
	if (!BossAttack) return false;
	TArray<FMVBossAttackChoice> Choices;
	for (UStateTreeState* Child : BossAttack->Children)
	{
		if (!Child) continue;
		bool bAttackTask = false;
		for (const FStateTreeEditorNode& Node : Child->Tasks)
		{
			bAttackTask |= Node.Node.GetScriptStruct() == FMVBossExecuteAttackTask::StaticStruct();
		}
		if (!bAttackTask) continue;
		FMVBossAttackChoice& Choice = Choices.AddDefaulted_GetRef();
		Choice.AttackName = Child->Name;
		Choice.AttackState = Child->GetLinkToState();
	}
	if (Choices.IsEmpty()) return false;
	Tree->Modify();
	BossAttack->Modify();
	BossAttack->Tasks.RemoveAll([](const FStateTreeEditorNode& Node)
	{
		return Node.Node.GetScriptStruct() == FMVBossExecuteAttackTask::StaticStruct()
			|| Node.Node.GetScriptStruct() == FMVBossSelectAttackTask::StaticStruct();
	});
	BossAttack->SelectionBehavior = EStateTreeStateSelectionBehavior::TryEnterState;
	auto& Selector = BossAttack->AddTask<FMVBossSelectAttackTask>();
	Selector.GetInstanceData().Choices = Choices;
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return false;
	FString Filename;
	if (!FPackageName::TryConvertLongPackageNameToFilename(Tree->GetOutermost()->GetName(),
		Filename, FPackageName::GetAssetPackageExtension())) return false;
	FSavePackageArgs Args;
	Args.TopLevelFlags = RF_Public | RF_Standalone;
	Args.Error = GError;
	if (!UPackage::SavePackage(Tree->GetOutermost(), Tree, *Filename, Args)) return false;
	UE_LOG(LogTemp, Display, TEXT("[BossSelectSetup] Saved: Choices=%d Asset=%s"), Choices.Num(), *Tree->GetPathName());
	return true;
}

void PopulateTutorialBossAttackTable()
{
	UDataTable* AttackTable = LoadObject<UDataTable>(
		nullptr,
		TEXT("/Game/Characters/NPC/Boss/TutorialBoss/DT_NewDataTable.DT_NewDataTable"));
	if (!AttackTable)
	{
		UE_LOG(LogTemp, Error, TEXT("TutorialBoss attack table load failed"));
		return;
	}

	if (AttackTable->GetRowStruct() != FMVTutorialBossSkillRow::StaticStruct())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("TutorialBoss attack table row struct must be FMVTutorialBossSkillRow. Actual=%s"),
			AttackTable->GetRowStruct() ? *AttackTable->GetRowStruct()->GetPathName() : TEXT("None"));
		return;
	}

	struct FAttackDefinition
	{
		FName RowName;
		const TCHAR* MontagePath;
		float PlayRate;
	};

	const FAttackDefinition Definitions[] = {
		{TEXT("BasicAttack1"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK1.AM_E1_SK1"), 1.0f},
		{TEXT("BasicAttack2"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK2.AM_E1_SK2"), 1.0f},
		{TEXT("BasicAttack3"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK3.AM_E1_SK3"), 1.0f},
		{TEXT("SkillQ"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK4.AM_E1_SK4"), 1.0f},
		{TEXT("SkillW"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK5.AM_E1_SK5"), 1.0f},
		{TEXT("Resonance"), TEXT("/Game/ArtAssets/Animations/Enemy/NamlessPuppet/AttackMontage/AM_E1_SK6.AM_E1_SK6"), 1.0f},
	};

	for (const FAttackDefinition& Definition : Definitions)
	{
		FMVTutorialBossSkillRow Row;
		Row.Montage = TSoftObjectPtr<UAnimMontage>(FSoftObjectPath(Definition.MontagePath));
		Row.PlayRate = Definition.PlayRate;
		Row.bStopOnExit = true;
		AttackTable->AddRow(Definition.RowName, Row);
	}

	AttackTable->Modify();
	AttackTable->MarkPackageDirty();
	UPackage* Package = AttackTable->GetOutermost();
	FString Filename;
	if (!FPackageName::TryConvertLongPackageNameToFilename(
		Package->GetName(), Filename, FPackageName::GetAssetPackageExtension()))
	{
		UE_LOG(LogTemp, Error, TEXT("TutorialBoss attack table package path conversion failed"));
		return;
	}

	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;
	if (!UPackage::SavePackage(Package, AttackTable, *Filename, SaveArgs))
	{
		UE_LOG(LogTemp, Error, TEXT("TutorialBoss attack table save failed: %s"), *Filename);
		return;
	}

	UE_LOG(LogTemp, Display, TEXT("TutorialBoss attack table populated: %s"), *Filename);
}

void AddBossAttackState(const TCHAR* AssetPath, const FName RowName)
{
	const bool bTutorialBoss = AssetPath && FCString::Stristr(AssetPath, TEXT("TutorialBoss")) != nullptr;
	UStateTree* StateTree = LoadObject<UStateTree>(nullptr, AssetPath);
	if (!StateTree)
	{
		UE_LOG(LogTemp, Error, TEXT("Boss StateTree load failed: %s"), AssetPath);
		return;
	}

	FObjectProperty* EditorDataProperty = FindFProperty<FObjectProperty>(UStateTree::StaticClass(), TEXT("EditorData"));
	UStateTreeEditorData* EditorData = EditorDataProperty
		? Cast<UStateTreeEditorData>(EditorDataProperty->GetObjectPropertyValue_InContainer(StateTree))
		: nullptr;
	if (!EditorData || EditorData->SubTrees.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Boss StateTree editor data missing: %s"), AssetPath);
		return;
	}

	UStateTreeState* RootState = EditorData->SubTrees[0];
	UStateTreeState* AttackState = nullptr;
	for (UStateTreeState* Child : RootState->Children)
	{
		if (Child && Child->Name == TEXT("BossAttack"))
		{
			AttackState = Child;
			break;
		}
	}

	if (!AttackState)
	{
		AttackState = &RootState->AddChildState(TEXT("BossAttack"));
	}

	if (AttackState->Tasks.IsEmpty())
	{
		TStateTreeEditorNode<FMVBossExecuteAttackTask>& TaskNode = AttackState->AddTask<FMVBossExecuteAttackTask>();
		TaskNode.GetInstanceData().AttackRow.DataTable = LoadObject<UDataTable>(
			nullptr,
			bTutorialBoss
				? TEXT("/Game/Characters/NPC/Boss/TutorialBoss/DT_NewDataTable.DT_NewDataTable")
				: TEXT("/Game/Table/Attack/NPC/E1/DT_E1_Attack.DT_E1_Attack"));
		TaskNode.GetInstanceData().AttackRow.RowName = bTutorialBoss ? TEXT("BasicAttack1") : RowName;
		TaskNode.GetInstanceData().AttackRange = 300.0f;
	}

	const TArray<TPair<FName, FName>> AttackPatterns = {
		{TEXT("BasicAttack1"), TEXT("HeavyAttack1")},
		{TEXT("BasicAttack2"), TEXT("HeavyAttack2")},
		{TEXT("SkillQ"), TEXT("HeavyAttack")},
		{TEXT("SkillW"), TEXT("HeavyAttack3")},
		{TEXT("Resonance"), TEXT("HeavyAttack4")},
	};

	UDataTable* AttackTable = LoadObject<UDataTable>(
		nullptr,
		AssetPath && FCString::Stristr(AssetPath, TEXT("TutorialBoss"))
			? TEXT("/Game/Characters/NPC/Boss/TutorialBoss/DT_NewDataTable.DT_NewDataTable")
			: TEXT("/Game/Table/Attack/NPC/E1/DT_E1_Attack.DT_E1_Attack"));
	for (const TPair<FName, FName>& Pattern : AttackPatterns)
	{
		const FName ResolvedRowName = bTutorialBoss ? Pattern.Key : Pattern.Value;
		UStateTreeState* PatternState = nullptr;
		for (UStateTreeState* Child : AttackState->Children)
		{
			if (Child && Child->Name == Pattern.Key)
			{
				PatternState = Child;
				break;
			}
		}

		if (!PatternState)
		{
			PatternState = &AttackState->AddChildState(Pattern.Key);
		}

		if (PatternState->Tasks.IsEmpty())
		{
			TStateTreeEditorNode<FMVBossExecuteAttackTask>& PatternTask = PatternState->AddTask<FMVBossExecuteAttackTask>();
			PatternTask.GetInstanceData().AttackRow.DataTable = AttackTable;
			PatternTask.GetInstanceData().AttackRow.RowName = ResolvedRowName;
			PatternTask.GetInstanceData().AttackRange = 300.0f;
		}
	}

	UStateTreeEditingSubsystem::ValidateStateTree(StateTree);
	FStateTreeCompilerLog CompilerLog;
	if (!UStateTreeEditingSubsystem::CompileStateTree(StateTree, CompilerLog))
	{
		UE_LOG(LogTemp, Error, TEXT("Boss StateTree compile failed: %s"), AssetPath);
		return;
	}

	StateTree->MarkPackageDirty();
	UPackage* Package = StateTree->GetOutermost();
	FString Filename;
	FPackageName::TryConvertLongPackageNameToFilename(
		Package->GetName(),
		Filename,
		FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.Error = GError;
	UPackage::SavePackage(Package, StateTree, *Filename, SaveArgs);
	UE_LOG(LogTemp, Display, TEXT("Boss StateTree updated: %s"), AssetPath);
}
}

UMaverickBossStateTreeCommandlet::UMaverickBossStateTreeCommandlet()
{
	IsServer = false;
	IsClient = false;
	IsEditor = true;
	LogToConsole = true;
}

int32 UMaverickBossStateTreeCommandlet::Main(const FString& Params)
{
	if (FParse::Param(*Params, TEXT("BossTestTables")))
	{
		const TCHAR* Bosses[] = {
			TEXT("/Game/Characters/NPC/Boss/DuelistComplete/BP_Duelist"),
			TEXT("/Game/Characters/NPC/Boss/Eelman/BP_Eelman")
		};
		const TCHAR* Tables[] = {
			TEXT("/Game/Characters/NPC/Boss/DuelistComplete/DT_DuelistBossCombatAttack"),
			TEXT("/Game/Characters/NPC/Boss/Eelman/DT_EelmanCombatAttack")
		};
		for (int32 Index = 0; Index < 2; ++Index)
		{
			UBlueprint* BP = LoadObject<UBlueprint>(nullptr, Bosses[Index]);
			auto* Table = LoadObject<UDataTable>(nullptr, Tables[Index]);
			auto* Boss = BP && BP->GeneratedClass ? Cast<AMVEnemy>(BP->GeneratedClass->GetDefaultObject()) : nullptr;
			if (!Boss || !Table) return 1;
			Boss->Modify();
			Boss->BossTestAttackTable = Table;
			FBlueprintEditorUtils::MarkBlueprintAsModified(BP);
			if (!BossBasicAttackSaveAsset(BP)) return 1;
		}
		return 0;
	}	if (FParse::Param(*Params, TEXT("DuelistExtractApproach"))) return MVDuelistExtractApproach() ? 0 : 1;
	if (FParse::Param(*Params, TEXT("DuelistDodgeChanceOnly")))
	{
		UBlueprint* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Characters/NPC/Boss/DuelistComplete/BP_Duelist.BP_Duelist"));
		if (!BP || !BP->SimpleConstructionScript) return 1;
		USimpleConstructionScript* SCS = BP->SimpleConstructionScript;
		if (SCS->GetAllNodes().ContainsByPredicate([](const USCS_Node* Node)
			{ return Node && Node->ComponentClass == UMVDuelistDodgeChanceComponent::StaticClass(); })) return 0;
		SCS->AddNode(SCS->CreateNode(UMVDuelistDodgeChanceComponent::StaticClass(), TEXT("DodgeChance")));
		FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
		return BP->Status != BS_Error && BossBasicAttackSaveAsset(BP) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("DuelistApproachOnly"))) return MVDuelistConfigureApproach() ? 0 : 1;
	if (FParse::Param(*Params, TEXT("ResonanceOnly"))) return MVDuelistResonanceConfigureStateTree() ? 0 : 1;
	if (FParse::Param(*Params, TEXT("FixBasicAttackState")))
	{
		return BossBasicAttackInspectStateTree(true) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("InspectBasicAttackState")))
	{
		return BossBasicAttackInspectStateTree() ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("BasicAttackOnly")))
	{
		return BossBasicAttackConfigure(false) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("VerifyBasicAttack")))
	{
		return BossBasicAttackConfigure(true) ? 0 : 1;
	}
	if (FParse::Param(*Params, TEXT("SelectAttackOnly")))
	{
		return BossSelectAttackConfigure() ? 0 : 1;
	}
	PopulateTutorialBossAttackTable();
	AddBossAttackState(TEXT("/Game/Characters/NPC/Boss/TutorialBoss/ST_TutorialBoss_Attack.ST_TutorialBoss_Attack"), TEXT("HeavyAttack1"));
	AddBossAttackState(TEXT("/Game/Characters/NPC/Boss/OtherBoss/ST_OtherBoss_Attack.ST_OtherBoss_Attack"), TEXT("HeavyAttack1"));

	UClass* ControllerClass = LoadObject<UClass>(nullptr, TEXT("/Game/Characters/NPC/Boss/TutorialBoss/BP_TutorialBossAIController.BP_TutorialBossAIController_C"));
	UStateTree* TutorialStateTree = LoadObject<UStateTree>(nullptr, TEXT("/Game/Characters/NPC/Boss/TutorialBoss/ST_TutorialBossAIStateTree.ST_TutorialBossAIStateTree"));
	if (ControllerClass && TutorialStateTree)
	{
		AActor* ControllerCDO = Cast<AActor>(ControllerClass->GetDefaultObject());
		TArray<UActorComponent*> Components;
		ControllerCDO->GetComponents(Components);
		for (UActorComponent* Component : Components)
		{
			if (UStateTreeAIComponent* StateTreeComponent = Cast<UStateTreeAIComponent>(Component))
			{
				StateTreeComponent->SetStateTree(TutorialStateTree);
				StateTreeComponent->MarkPackageDirty();
				UE_LOG(LogTemp, Display, TEXT("Tutorial StateTree assigned to controller"));
			}
		}
	}

	UClass* BossClass = LoadObject<UClass>(nullptr, TEXT("/Game/Characters/NPC/Boss/TutorialBoss/BP_TutorialBoss.BP_TutorialBoss_C"));
	if (BossClass && TutorialStateTree)
	{
		AActor* BossCDO = Cast<AActor>(BossClass->GetDefaultObject());
		TArray<UActorComponent*> Components;
		BossCDO->GetComponents(Components);
		for (UActorComponent* Component : Components)
		{
			if (UStateTreeAIComponent* StateTreeComponent = Cast<UStateTreeAIComponent>(Component))
			{
				StateTreeComponent->SetStateTree(TutorialStateTree);
				StateTreeComponent->MarkPackageDirty();
				UE_LOG(LogTemp, Display, TEXT("Tutorial StateTree assigned to boss"));
			}
		}
	}
	return 0;
}
