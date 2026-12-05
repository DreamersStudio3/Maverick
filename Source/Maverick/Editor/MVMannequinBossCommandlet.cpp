#include "Editor/MVMannequinBossCommandlet.h"
#include "AI/Controller/MVMannequinBossController.h"
#include "AI/AITask/MVMannequinChaseTask.h"
#include "AI/AITask/MVMannequinStrafeTask.h"
#include "AI/AITask/MVDuelistApproachTask.h"
#include "Combat/Boss/Duelist/MVDuelistApproachComponent.h"
#include "Combat/Boss/Duelist/MVDuelistChainPullAbility.h"
#include "Combat/Boss/Duelist/MVAnimNotify_DuelistFireChain.h"
#include "Engine/SimpleConstructionScript.h"
#include "Engine/SCS_Node.h"
#include "Tables/MVSkillDataTableColumn.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimMontage.h"
#include "Animation/NotifyStates/MVAnimNotifyState_Ability.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Character/NPC/Enemy/MVMannequinBoss.h"
#include "Combat/Boss/Mannequin/MVMannequinLocomotionComponent.h"
#include "Combat/Boss/Mannequin/MVMannequinDodgeChanceComponent.h"
#include "AI/Task/MVEnemyDodgeActionTask.h"
#include "Animation/NotifyStates/MVAnimNotifyState_Invincible.h"
#include "Tags/MVGameplayTags.h"
#include "Combat/Common/MVBoxDamageAbility.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Blueprint.h"
#include "Engine/DataTable.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "StateTree.h"
#include "StateTreeEditorData.h"
#include "StateTreeState.h"
#include "StateTreeCompilerLog.h"
#include "StateTreeEditingSubsystem.h"
#include "Components/StateTreeAIComponentSchema.h"
#include "UObject/SavePackage.h"

static bool ConfigureMannequinEvasion(UBlueprint* BP, USkeletalMesh* Mesh, const FString& Folder, TArray<UObject*>& Assets)
{
	auto* Source = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/ArtAssets/Animations/PC/OneHand/Dodge/AM_1H_Step_B"));
	if (!BP || !Source || Source->GetSkeleton() != Mesh->GetSkeleton()) return false;
	FKismetEditorUtilities::CompileBlueprint(BP);
	auto* Boss = Cast<AMVMannequinBoss>(BP->GeneratedClass->GetDefaultObject());
	if (!Boss || !Boss->DodgeChance || BP->Status == BS_Error) return false;
	auto* Montage = LoadObject<UAnimMontage>(nullptr, *(Folder + TEXT("Animations/AM_MannequinBoss_Dash_B")));
	if (!Montage) Montage = DuplicateObject<UAnimMontage>(Source, CreatePackage(*(Folder + TEXT("Animations/AM_MannequinBoss_Dash_B"))), TEXT("AM_MannequinBoss_Dash_B"));
	// 회피의 무적 구간만 보존하고 플레이어 입력·회복·탈출 조작 알림은 제외한다
	Montage->Notifies.RemoveAll([](const FAnimNotifyEvent& Event)
	{
		return !Event.NotifyStateClass || !Event.NotifyStateClass->IsA<UMVAnimNotifyState_Invincible>();
	});
	Montage->BlendIn.SetBlendTime(0.04f);
	Montage->BlendOut.SetBlendTime(0.04f);
	Montage->RefreshCacheData();
	Boss->DodgeChance->EvasionMontage = Montage;
	Boss->DodgeChance->BackDashDuration = 0.3f;
	Boss->DodgeChance->bUseAnimationRootMotion = true;
	for (USCS_Node* Node : BP->SimpleConstructionScript->GetAllNodes())
		if (auto* Approach = Cast<UMVDuelistApproachComponent>(Node->ComponentTemplate)) Approach->DashStartDistance = 350.f;
	auto* Table = LoadObject<UDataTable>(nullptr, *(Folder + TEXT("DT_MannequinBossDodge")));
	if (!Table) Table = NewObject<UDataTable>(CreatePackage(*(Folder + TEXT("DT_MannequinBossDodge"))), TEXT("DT_MannequinBossDodge"), RF_Public | RF_Standalone);
	Table->RowStruct = FMVDodgeActionRow::StaticStruct();
	FMVDodgeActionRow Row;
	Row.Montage = FSoftObjectPath(Montage);
	Row.PlayRate = 1.f;
	Row.bLocksMovement = true;
	Row.bCanBeInterrupted = false;
	Table->AddRow(TEXT("BackStep"), Row);
	auto* Tree = LoadObject<UStateTree>(nullptr, *(Folder + TEXT("ST_MannequinBoss")));
	auto* Data = Tree ? Cast<UStateTreeEditorData>(Tree->EditorData) : nullptr;
	if (!Data || Data->SubTrees.IsEmpty()) return false;
	UStateTreeState* Root = Data->SubTrees[0];
	UStateTreeState* Evasion = nullptr;
	for (UStateTreeState* State : Root->Children) if (State->Name == TEXT("Evasion")) Evasion = State;
	if (!Evasion) Evasion = &Root->AddChildState(TEXT("Evasion"));
	Evasion->Tasks.Reset();
	Evasion->Transitions.Reset();
	Evasion->TasksCompletion = EStateTreeTaskCompletionType::All;
	auto& Task = Evasion->AddTask<FMVEnemyDodgeActionTask>().GetInstanceData();
	Task.DodgeChooserTable.Reset();
	Task.FallbackDodgeActionRow.ActionRow.DataTable = Table;
	Task.FallbackDodgeActionRow.ActionRow.RowName = TEXT("BackStep");
	Task.bCancelActionOnExit = true;
	Evasion->AddTask<FMVDuelistWaitForEvasion>();
	Evasion->AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, Root->Children[0]);
	for (UStateTreeState* State : Root->Children)
	{
		if (State == Evasion) continue;
		const bool bHasTransition = State->Transitions.ContainsByPredicate([Evasion](const FStateTreeTransition& Transition)
		{
			return Transition.Trigger == EStateTreeTransitionTrigger::OnEvent
				&& Transition.RequiredEvent.Tag == MVGameplayTags::AI_Event_AttackNotice && Transition.State.ID == Evasion->ID;
		});
		if (!bHasTransition)
			State->AddTransition(EStateTreeTransitionTrigger::OnEvent, MVGameplayTags::AI_Event_AttackNotice,
				EStateTreeTransitionType::GotoState, Evasion).Priority = EStateTreeTransitionPriority::High;
	}
	Data->RemoveInvalidBindings();
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return false;
	Assets.AddUnique(Montage);
	Assets.AddUnique(Table);
	Assets.AddUnique(Tree);
	Assets.AddUnique(BP);
	return true;
}

static bool ConfigureMannequinCombatRange(UBlueprint* BP, const FString& Folder, TArray<UObject*>& Assets)
{
	if (!BP || !BP->SimpleConstructionScript) return false;
	bool bFoundApproach = false;
	for (USCS_Node* Node : BP->SimpleConstructionScript->GetAllNodes())
		if (auto* Approach = Cast<UMVDuelistApproachComponent>(Node->ComponentTemplate))
		{
			Approach->bUseAttackRangeForDash = true;
			bFoundApproach = true;
		}
	if (!bFoundApproach) return false;
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error) return false;
	auto* Tree = LoadObject<UStateTree>(nullptr, *(Folder + TEXT("ST_MannequinBoss")));
	auto* Data = Tree ? Cast<UStateTreeEditorData>(Tree->EditorData) : nullptr;
	if (!Data || Data->SubTrees.IsEmpty()) return false;
	UStateTreeState* Chase = nullptr;
	UStateTreeState* Dash = nullptr;
	UStateTreeState* Attack = nullptr;
	for (UStateTreeState* State : Data->SubTrees[0]->Children)
	{
		if (State->Name == TEXT("Chase")) Chase = State;
		if (State->Name == TEXT("ApproachDash")) Dash = State;
		if (State->Name == TEXT("Attack")) Attack = State;
	}
	if (!Chase || !Dash || !Attack) return false;
	// 범위 판정은 Chase 완료로 통일하고, 대시 불가 시 다음 Attack 전환을 즉시 선택한다.
	Chase->Transitions.RemoveAll([Dash, Attack](const FStateTreeTransition& Transition)
	{
		return (Transition.Trigger == EStateTreeTransitionTrigger::OnTick || Transition.Trigger == EStateTreeTransitionTrigger::OnStateSucceeded)
			&& (Transition.State.ID == Dash->ID || Transition.State.ID == Attack->ID);
	});
	Chase->AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, Dash);
	Chase->AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, Attack);
	Data->RemoveInvalidBindings();
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return false;
	Assets.AddUnique(BP);
	Assets.AddUnique(Tree);
	return true;
}

static bool ConfigureMannequinStrafe(UBlueprint* BP, const FString& Folder, TArray<UObject*>& Assets)
{
	if (!BP) return false;
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error) return false;
	auto* Tree = LoadObject<UStateTree>(nullptr, *(Folder + TEXT("ST_MannequinBoss")));
	auto* Data = Tree ? Cast<UStateTreeEditorData>(Tree->EditorData) : nullptr;
	if (!Data || Data->SubTrees.IsEmpty()) return false;
	UStateTreeState* Root = Data->SubTrees[0];
	UStateTreeState* Chase = nullptr;
	UStateTreeState* Evasion = nullptr;
	UStateTreeState* Strafe = nullptr;
	for (UStateTreeState* State : Root->Children)
	{
		if (State->Name == TEXT("Chase")) Chase = State;
		if (State->Name == TEXT("Evasion")) Evasion = State;
		if (State->Name == TEXT("Strafe")) Strafe = State;
	}
	if (!Chase || !Evasion) return false;
	if (!Strafe)
	{
		Strafe = &Root->AddChildState(TEXT("Strafe"));
		Strafe->AddEnterCondition<FMVMannequinCanStrafe>();
		Strafe->AddTask<FMVMannequinStrafeTask>();
		Strafe->AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, Chase);
		Strafe->AddTransition(EStateTreeTransitionTrigger::OnEvent, MVGameplayTags::AI_Event_AttackNotice,
			EStateTreeTransitionType::GotoState, Evasion).Priority = EStateTreeTransitionPriority::High;
	}
	const bool bAlreadyLinked = Chase->Transitions.ContainsByPredicate([Strafe](const FStateTreeTransition& Transition)
	{
		return Transition.Trigger == EStateTreeTransitionTrigger::OnTick && Transition.State.ID == Strafe->ID;
	});
	if (!bAlreadyLinked) Chase->AddTransition(EStateTreeTransitionTrigger::OnTick, EStateTreeTransitionType::GotoState, Strafe);
	Data->RemoveInvalidBindings();
	UStateTreeEditingSubsystem::ValidateStateTree(Tree);
	FStateTreeCompilerLog Log;
	if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return false;
	Assets.AddUnique(BP);
	Assets.AddUnique(Tree);
	return true;
}

int32 UMVMannequinBossCommandlet::Main(const FString& Params)
{
	const FString Folder = TEXT("/Game/Characters/NPC/Boss/MannequinBoss/");
	const bool bDashAnimationOnly = FParse::Param(*Params, TEXT("DashAnimationOnly"));
	const bool bDashDistanceOnly = FParse::Param(*Params, TEXT("DashDistanceOnly"));
	const bool bEvasionOnly = FParse::Param(*Params, TEXT("EvasionOnly"));
	const bool bCombatRangeOnly = FParse::Param(*Params, TEXT("CombatRangeOnly"));
	const bool bStrafeOnly = FParse::Param(*Params, TEXT("StrafeOnly"));
	TArray<UObject*> Assets;
	auto Save = [](UObject* Asset)
	{
		FString File;
		if (!FPackageName::TryConvertLongPackageNameToFilename(Asset->GetOutermost()->GetName(), File, FPackageName::GetAssetPackageExtension())) return false;
		FSavePackageArgs Args;
		Args.TopLevelFlags = RF_Public | RF_Standalone;
		Asset->GetOutermost()->FullyLoad();
		Asset->MarkPackageDirty();
		return UPackage::SavePackage(Asset->GetOutermost(), Asset, *File, Args);
	};
	auto SaveAssets = [&Assets, &Save]()
	{
		for (UObject* Asset : Assets)
		{
			Asset->SetFlags(RF_Public | RF_Standalone);
			FAssetRegistryModule::AssetCreated(Asset);
			if (!Save(Asset)) return false;
		}
		return true;
	};
	if (bStrafeOnly)
	{
		auto* BP = LoadObject<UBlueprint>(nullptr, *(Folder + TEXT("BP_MannequinBoss")));
		if (!ConfigureMannequinStrafe(BP, Folder, Assets) || !SaveAssets()) return 1;
		UE_LOG(LogTemp, Display, TEXT("[MannequinStrafe] BP and StateTree saved"));
		return 0;
	}
	auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/ArtAssets/Mannequins/Meshes/SKM_Manny_Simple"));
	if (bCombatRangeOnly)
	{
		auto* BP = LoadObject<UBlueprint>(nullptr, *(Folder + TEXT("BP_MannequinBoss")));
		if (!ConfigureMannequinCombatRange(BP, Folder, Assets) || !SaveAssets()) return 1;
		UE_LOG(LogTemp, Display, TEXT("[MannequinCombatRange] BP and StateTree saved, AttackRange is the shared decision radius"));
		return 0;
	}
	auto* PlayerAnim = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Characters/AnimBP/ABP_Base"));
	if (!Mesh || !PlayerAnim || PlayerAnim->TargetSkeleton != Mesh->GetSkeleton()) return 1;
	auto* PlayerLayer = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Characters/AnimBP/AnimLayer/ABP_PlayerOneHand"));
	if (!PlayerLayer || !PlayerLayer->GeneratedClass) return 1;
	if (bEvasionOnly)
	{
		auto* BP = LoadObject<UBlueprint>(nullptr, *(Folder + TEXT("BP_MannequinBoss")));
		if (!ConfigureMannequinEvasion(BP, Mesh, Folder, Assets) || !SaveAssets()) return 1;
		UE_LOG(LogTemp, Display, TEXT("[MannequinBoss] Evasion configured, %d assets saved, dash start 350cm"), Assets.Num());
		return 0;
	}
	UDataTable* Table = nullptr;
	if (!bDashAnimationOnly && !bDashDistanceOnly)
	{
		Table = LoadObject<UDataTable>(nullptr, *(Folder + TEXT("DT_MannequinBossAttack")));
		if (!Table) Table = NewObject<UDataTable>(CreatePackage(*(Folder + TEXT("DT_MannequinBossAttack"))), TEXT("DT_MannequinBossAttack"), RF_Public | RF_Standalone);
		Table->RowStruct = FMVSkillDataTableColumn::StaticStruct();
		for (int32 Index = 1; Index <= 2; ++Index)
		{
			const FString SourcePath = FString::Printf(TEXT("/Game/ArtAssets/Animations/PC/OneHand/Weapon/Yone/BasicAttack/LightAttack/AM_1H_Yone_LA%d"), Index);
			auto* Source = LoadObject<UAnimMontage>(nullptr, *SourcePath);
			if (!Source || Source->GetSkeleton() != Mesh->GetSkeleton()) return 1;
			const FString Name = FString::Printf(TEXT("AM_MannequinBoss_Attack%d"), Index);
			auto* Montage = LoadObject<UAnimMontage>(nullptr, *(Folder + TEXT("Animations/") + Name));
			if (!Montage) Montage = DuplicateObject<UAnimMontage>(Source, CreatePackage(*(Folder + TEXT("Animations/") + Name)), *Name);
			Montage->Notifies.Reset();
			FAnimNotifyEvent& Event = Montage->Notifies.AddDefaulted_GetRef();
			auto* Notify = NewObject<UMVAnimNotifyState_Ability>(Montage);
			Notify->AbilityClass = UMVBoxDamageAbility::StaticClass();
			Notify->AbilityIndex = 0;
			Event.NotifyStateClass = Notify;
			Event.NotifyName = TEXT("BossAttackWindow");
			Event.Link(Montage, 0.2f);
			Event.SetDuration(0.35f);
			Event.EndLink.Link(Montage, 0.55f);
			Montage->RefreshCacheData();
			FMVSkillDataTableColumn Row;
			Row.Montage = FSoftObjectPath(Montage);
			Row.AbilityReference = UMVBoxDamageAbility::StaticClass();
			Row.bLocksMovement = true;
			Row.bCanBeInterrupted = true;
			Table->AddRow(FName(*FString::Printf(TEXT("BasicAttack%d"), Index)), Row);
			Assets.Add(Montage);
		}
		Assets.Add(Table);
		// 전투 기능은 기존 공개 Ability를 재사용하고, 몽타주는 플레이어 스켈레톤으로 교체한다
		auto* SourceTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Characters/NPC/Boss/DuelistComplete/DT_DuelistBossCombatAttack"));
		if (!SourceTable) return 1;
		const TCHAR* SkillRows[] = {TEXT("SkillQ"), TEXT("SkillW")};
		const TCHAR* PlayerSkills[] = {
			TEXT("/Game/ArtAssets/Animations/PC/OneHand/Weapon/Yone/Skills/AM_1H_Yone_SkillB"),
			TEXT("/Game/ArtAssets/Animations/PC/OneHand/Weapon/Yone/Skills/AM_1H_Yone_SkillA_1")};
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(SkillRows); ++Index)
		{
			const auto* SourceRow = SourceTable->FindRow<FMVSkillDataTableColumn>(SkillRows[Index], TEXT("MannequinSkills"));
			auto* Source = LoadObject<UAnimMontage>(nullptr, PlayerSkills[Index]);
			if (!SourceRow || !Source || Source->GetSkeleton() != Mesh->GetSkeleton()) return 1;
			const FString Name = FString::Printf(TEXT("AM_MannequinBoss_%s"), SkillRows[Index]);
			auto* Montage = LoadObject<UAnimMontage>(nullptr, *(Folder + TEXT("Animations/") + Name));
			if (!Montage) Montage = DuplicateObject<UAnimMontage>(Source, CreatePackage(*(Folder + TEXT("Animations/") + Name)), *Name);
			Montage->Notifies.Reset();
			FAnimNotifyEvent& Window = Montage->Notifies.AddDefaulted_GetRef();
			auto* Notify = NewObject<UMVAnimNotifyState_Ability>(Montage);
			Notify->AbilityClass = SourceRow->AbilityReference;
			Notify->AbilityIndex = 0;
			Window.NotifyStateClass = Notify;
			Window.NotifyName = TEXT("SkillAbilityWindow");
			Window.Link(Montage, 0.05f);
			Window.SetDuration(FMath::Max(0.1f, Montage->GetPlayLength() - 0.1f));
			Window.EndLink.Link(Montage, Montage->GetPlayLength() - 0.05f);
			if (SourceRow->AbilityReference->IsChildOf(UMVDuelistChainPullAbility::StaticClass()))
			{
				auto& Fire = Montage->Notifies.AddDefaulted_GetRef();
				Fire.Notify = NewObject<UMVAnimNotify_DuelistFireChain>(Montage);
				Fire.NotifyName = TEXT("FireChain");
				Fire.Link(Montage, FMath::Min(0.35f, Montage->GetPlayLength() * 0.4f));
			}
			Montage->RefreshCacheData();
			FMVSkillDataTableColumn Row = *SourceRow;
			Row.Montage = FSoftObjectPath(Montage);
			Row.DefaultStartSection = NAME_None;
			Table->AddRow(SkillRows[Index], Row);
			Assets.Add(Montage);
		}
		auto* Tree = LoadObject<UStateTree>(nullptr, *(Folder + TEXT("ST_MannequinBoss")));
		if (!Tree) Tree = NewObject<UStateTree>(CreatePackage(*(Folder + TEXT("ST_MannequinBoss"))), TEXT("ST_MannequinBoss"), RF_Public | RF_Standalone);
		auto* Data = NewObject<UStateTreeEditorData>(Tree);
		Tree->EditorData = Data;
		Data->Schema = NewObject<UStateTreeAIComponentSchema>(Data);
		auto& Root = Data->AddSubTree(TEXT("Root"));
		auto& Chase = Root.AddChildState(TEXT("Chase"));
		auto& Dash = Root.AddChildState(TEXT("ApproachDash"));
		auto& Attack = Root.AddChildState(TEXT("Attack"));
		Chase.AddTask<FMVMannequinChaseTask>();
		Dash.AddEnterCondition<FMVDuelistCanApproach>();
		Dash.AddTask<FMVDuelistApproachTask>();
		Attack.AddTask<FMVMannequinAttackTask>();
		Chase.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, &Dash);
		Chase.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, &Attack);
		Chase.AddTransition(EStateTreeTransitionTrigger::OnStateFailed, EStateTreeTransitionType::Succeeded);
		Dash.AddTransition(EStateTreeTransitionTrigger::OnStateSucceeded, EStateTreeTransitionType::GotoState, &Attack);
		Dash.AddTransition(EStateTreeTransitionTrigger::OnStateFailed, EStateTreeTransitionType::GotoState, &Chase);
		Attack.AddTransition(EStateTreeTransitionTrigger::OnStateCompleted, EStateTreeTransitionType::GotoState, &Chase);
		UStateTreeEditingSubsystem::ValidateStateTree(Tree);
		FStateTreeCompilerLog Log;
		if (!UStateTreeEditingSubsystem::CompileStateTree(Tree, Log)) return 1;
		Assets.Add(Tree);
	}
	const FString BPName = TEXT("BP_MannequinBoss");
	UBlueprint* BP = LoadObject<UBlueprint>(nullptr, *(Folder + BPName));
	if (!BP) BP = FKismetEditorUtilities::CreateBlueprint(AMVMannequinBoss::StaticClass(), CreatePackage(*(Folder + BPName)), *BPName, BPTYPE_Normal, UBlueprint::StaticClass(), UBlueprintGeneratedClass::StaticClass());
	if (!BP) return 1;
	if (BP->ParentClass != AMVMannequinBoss::StaticClass())
	{
		BP->ParentClass = AMVMannequinBoss::StaticClass();
		FBlueprintEditorUtils::RefreshAllNodes(BP);
		FKismetEditorUtilities::CompileBlueprint(BP);
	}
	USCS_Node* ApproachNode = nullptr;
	for (USCS_Node* Node : BP->SimpleConstructionScript->GetAllNodes())
		if (Node->ComponentClass == UMVDuelistApproachComponent::StaticClass()) ApproachNode = Node;
	if (!ApproachNode)
	{
		ApproachNode = BP->SimpleConstructionScript->CreateNode(UMVDuelistApproachComponent::StaticClass(), TEXT("Approach"));
		BP->SimpleConstructionScript->AddNode(ApproachNode);
	}
	auto* Approach = CastChecked<UMVDuelistApproachComponent>(ApproachNode->ComponentTemplate);
	Approach->bUseAttackRangeForDash = true;
	if (bDashDistanceOnly)
	{
		float RequestedDistance = 350.f;
		FParse::Value(*Params, TEXT("DashStartDistance="), RequestedDistance);
		if (RequestedDistance <= Approach->AttackRange) return 1;
		Approach->DashStartDistance = RequestedDistance;
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (BP->Status == BS_Error) return 1;
		Assets.Add(BP);
		if (!SaveAssets()) return 1;
		UE_LOG(LogTemp, Display, TEXT("[MannequinBoss] Dash start distance configured: %.1fcm, BP saved"), RequestedDistance);
		return 0;
	}
	const TCHAR* DashDirections[] = {TEXT("F"), TEXT("L"), TEXT("R")};
	TArray<UAnimMontage*> DashMontages;
	for (const TCHAR* Direction : DashDirections)
	{
		const FString SourcePath = FString::Printf(TEXT("/Game/ArtAssets/Animations/PC/OneHand/Dodge/AM_1H_Step_%s"), Direction);
		auto* Source = LoadObject<UAnimMontage>(nullptr, *SourcePath);
		if (!Source || Source->GetSkeleton() != Mesh->GetSkeleton()) return 1;
		const FString Name = FString::Printf(TEXT("AM_MannequinBoss_Dash_%s"), Direction);
		auto* Montage = LoadObject<UAnimMontage>(nullptr, *(Folder + TEXT("Animations/") + Name));
		if (!Montage) Montage = DuplicateObject<UAnimMontage>(Source, CreatePackage(*(Folder + TEXT("Animations/") + Name)), *Name);
		Montage->Notifies.Reset();
		Montage->BlendIn.SetBlendTime(0.04f);
		Montage->BlendOut.SetBlendTime(0.04f);
		Montage->RefreshCacheData();
		DashMontages.Add(Montage);
		Assets.Add(Montage);
	}
	Approach->DashForwardMontage = DashMontages[0];
	Approach->DashLeftMontage = DashMontages[1];
	Approach->DashRightMontage = DashMontages[2];
	Approach->bUseAnimationRootMotion = true;
	Approach->DashPlayRate = 1.f;
	if (bDashAnimationOnly)
	{
		FKismetEditorUtilities::CompileBlueprint(BP);
		if (BP->Status == BS_Error) return 1;
		Assets.Add(BP);
		if (!SaveAssets()) return 1;
		UE_LOG(LogTemp, Display, TEXT("[MannequinBoss] Dash animations configured, %d assets saved"), Assets.Num());
		return 0;
	}
	Approach->DashMaterial = nullptr;
	Approach->AttackRange = 220.f;
	Approach->DashStartDistance = 350.f;
	Approach->StopRange = 180.f;
	Approach->MaxTravel = 350.f;
	Approach->Duration = 0.6f;
	FKismetEditorUtilities::CompileBlueprint(BP);
	if (BP->Status == BS_Error) return 1;
	if (!ConfigureMannequinEvasion(BP, Mesh, Folder, Assets)) return 1;
	if (!ConfigureMannequinStrafe(BP, Folder, Assets)) return 1;
	auto* Boss = CastChecked<AMVMannequinBoss>(BP->GeneratedClass->GetDefaultObject());
	Boss->BossLocomotion->LocomotionLayer = PlayerLayer->GeneratedClass;
	Boss->GetMesh()->SetSkeletalMeshAsset(Mesh);
	Boss->GetMesh()->SetAnimInstanceClass(PlayerAnim->GeneratedClass);
	Boss->GetMesh()->SetRelativeLocation(FVector(0, 0, -90));
	Boss->GetMesh()->SetRelativeRotation(FRotator(0, -90, 0));
	Boss->AIControllerClass = AMVMannequinBossController::StaticClass();
	Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	Boss->BossTestAttackTable = Table;
	Boss->bUseControllerRotationYaw = false;
	Boss->GetCharacterMovement()->bOrientRotationToMovement = true;
	Boss->GetCharacterMovement()->RotationRate = FRotator(0, 360, 0);
	Boss->GetCharacterMovement()->MaxWalkSpeed = 300.f;
	BP->MarkPackageDirty();
	Assets.AddUnique(BP);
	if (!SaveAssets()) return 1;
	UE_LOG(LogTemp, Display, TEXT("[MannequinBoss] Player animations configured, %d assets saved"), Assets.Num());
	return 0;
}
