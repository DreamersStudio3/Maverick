#include "Components/MVActionComponent.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/DataTable.h"
#include "GameFramework/Character.h"
#include "Tables/MVTableManager.h"
#include "Tags/MVGameplayTags.h"
#include "Components/MVInputManagerComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogMVActionComponent, Log, All);

namespace
{
FName MVActionTableNameFromDataTable(const UDataTable* DataTable)
{
	if (!DataTable)
	{
		return NAME_None;
	}

	FString TableName = DataTable->GetName();
	TableName.RemoveFromStart(TEXT("DT_"));
	return FName(*TableName);
}
}

UMVActionComponent::UMVActionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UMVActionComponent::BeginPlay()
{
	Super::BeginPlay();

}

void UMVActionComponent::SetCharacterIndexCode(const FGameplayTag NewCharacterIndexCode)
{
	CharacterIndexCode = NewCharacterIndexCode;
}

FGameplayTag UMVActionComponent::GetCharacterIndexCode() const
{
	return CharacterIndexCode;
}

bool UMVActionComponent::TryStartActionFromTable(
	const FName ActionTableName,
	const FName ActionRowName,
	FName StartSection,
	const EMVActionDomain ActionDomain)
{
	if (ActionTableName.IsNone() || ActionRowName.IsNone())
	{
		return false;
	}

	if (IsActionRunning())
	{
		return false;
	}

	const FMVActionRow* ActionRow = FindActionRow(ActionTableName, ActionRowName);
	if (!ActionRow)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row was not resolved. Table=%s, RowName=%s."),
			*ActionTableName.ToString(),
			*ActionRowName.ToString());
		return false;
	}

	return TryStartResolvedAction(ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain);
}

bool UMVActionComponent::TryStartActionFromRowHandle(
	const FDataTableRowHandle ActionRowHandle,
	FName StartSection,
	const float BlendoutTime,
	const EMVActionDomain ActionDomain)
{
	return TryStartActionFromRowHandleWithPlayRate(
		ActionRowHandle, StartSection, BlendoutTime, ActionDomain, 1.0f);
}

bool UMVActionComponent::TryStartActionFromRowHandleWithPlayRate(
	const FDataTableRowHandle ActionRowHandle,
	FName StartSection,
	const float BlendoutTime,
	const EMVActionDomain ActionDomain,
	const float PlayRateMultiplier)
{
	FName ActionTableName = NAME_None;
	FName ActionRowName = NAME_None;
	const FMVActionRow* ActionRow = FindActionRow(ActionRowHandle, ActionTableName, ActionRowName);
	if (!ActionRow)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row handle was not resolved. Table=%s, RowName=%s."),
			*GetNameSafe(ActionRowHandle.DataTable),
			*ActionRowHandle.RowName.ToString());
		return false;
	}
	if (IsActionRunning() && CanInterruptActiveAction())
	{
		return TryOverrideActiveAction(
			ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain, PlayRateMultiplier, BlendoutTime);
	}

	return TryStartResolvedAction(ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain, PlayRateMultiplier);
}

bool UMVActionComponent::TryAdditiveFromRowHandle(FDataTableRowHandle ActionRowHandle, FName StartSection, const float BlendoutTime)
{
	FName ActionTableName = NAME_None;
	FName ActionRowName = NAME_None;
	const FMVActionRow* ActionRow = FindActionRow(ActionRowHandle, ActionTableName, ActionRowName);

	if (!ActionRow)
	{
		return false;
	}

	const float PlayRate = ActionRow->PlayRate > 0.0f ? ActionRow->PlayRate : 1.0f;

	UObject* MontageObject = ActionRow->Montage.TryLoad();
	UAnimMontage* ActionMontage = Cast<UAnimMontage>(MontageObject);
	if (!ActionMontage)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	if (!AnimInstance)
	{
		return false;
	}

	const float MontageDuration = AnimInstance->Montage_Play(ActionMontage, PlayRate);
	if (MontageDuration < 0.0f)
	{
		return false;
	}

	if (StartSection.IsNone())
	{
		StartSection = ActionRow->DefaultStartSection;
	}

	if (!StartSection.IsNone())
	{
		AnimInstance->Montage_JumpToSection(StartSection, ActionMontage);
	}

	return true;
}

bool UMVActionComponent::PauseActiveAction()
{
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	UAnimMontage* ActionMontage = ActiveActionMontage.Get();
	if (!AnimInstance || !ActionMontage)
	{
		return false;
	}

	AnimInstance->Montage_Pause(ActionMontage);
	return true;
}

bool UMVActionComponent::ResumeActiveAction()
{
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	UAnimMontage* ActionMontage = ActiveActionMontage.Get();
	if (!AnimInstance || !ActionMontage)
	{
		return false;
	}

	AnimInstance->Montage_Resume(ActionMontage);
	return true;
}

bool UMVActionComponent::TryStartResolvedAction(
	const FName ActionTableName,
	const FName ActionRowName,
	const FMVActionRow& ActionRow,
	FName StartSection,
	const EMVActionDomain ActionDomain,
	const float PlayRateMultiplier)
{
	if (ActionTableName.IsNone() || ActionRowName.IsNone())
	{
		return false;
	}

	//if(!CanInterruptActiveAction())
	if (IsActionRunning())
	{
		return false;
	}

	const float RowPlayRate = ActionRow.PlayRate > 0.0f ? ActionRow.PlayRate : 1.0f;
	const float SafeMultiplier =
		FMath::IsFinite(PlayRateMultiplier) && PlayRateMultiplier > 0.0f
			? PlayRateMultiplier
			: 1.0f;
	const float PlayRate = RowPlayRate * SafeMultiplier;

	OnActionPreparing.Broadcast(ActionTableName, ActionRowName);

	UAnimMontage* ActionMontage = ResolveActionRowMontage(ActionTableName, ActionRowName, ActionRow);
	if (!ActionMontage)
	{
		return false;
	}

	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	if (!AnimInstance)
	{
		return false;
	}

	const float MontageDuration = AnimInstance->Montage_Play(ActionMontage, PlayRate);
	if (MontageDuration <= 0.0f)
	{
		return false;
	}

	if (StartSection.IsNone())
	{
		StartSection = ActionRow.DefaultStartSection;
	}

	if (!StartSection.IsNone())
	{
		AnimInstance->Montage_JumpToSection(StartSection, ActionMontage);
	}

	ActiveActionTableName = ActionTableName;
	ActiveActionRowName = ActionRowName;
	ActiveActionMontage = ActionMontage;
	ActiveActionDomain = ActionDomain;
	ActiveActionInstanceId = ++NextActionInstanceId;
	bActiveActionCanBeInterrupted = ActionRow.bCanBeInterrupted;

	FOnMontageEnded EndDelegate;
	EndDelegate.BindUObject(this, &UMVActionComponent::HandleActionMontageEnded, ActiveActionInstanceId);
	AnimInstance->Montage_SetEndDelegate(EndDelegate, ActionMontage);

	OnActionStarted.Broadcast(ActionTableName, ActionRowName);
	
	return true;
}

bool UMVActionComponent::TryTransitionActionFromTable(
	const FName ActionTableName,
	const FName ActionRowName,
	const FName StartSection,
	const float BlendOutTime,
	const EMVActionDomain ActionDomain)
{
	if (ActionTableName.IsNone() || ActionRowName.IsNone())
	{
		return false;
	}

	if (!IsActionRunning())
	{
		return TryStartActionFromTable(ActionTableName, ActionRowName, StartSection, ActionDomain);
	}

	const FMVActionRow* ActionRow = FindActionRow(ActionTableName, ActionRowName);
	if (!ActionRow)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row transition was not resolved. Table=%s, RowName=%s."),
			*ActionTableName.ToString(),
			*ActionRowName.ToString());
		return false;
	}

	return TryOverrideActiveAction(
		ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain, 1.0f, BlendOutTime);
}

bool UMVActionComponent::TryTransitionActionFromRowHandle(
	const FDataTableRowHandle ActionRowHandle,
	const FName StartSection,
	const float BlendOutTime,
	const EMVActionDomain ActionDomain)
{
	return TryTransitionActionFromRowHandleWithPlayRate(
		ActionRowHandle, StartSection, BlendOutTime, ActionDomain, 1.0f);
}

bool UMVActionComponent::TryTransitionActionFromRowHandleWithPlayRate(
	const FDataTableRowHandle ActionRowHandle,
	const FName StartSection,
	const float BlendOutTime,
	const EMVActionDomain ActionDomain,
	const float PlayRateMultiplier)
{
	FName ActionTableName = NAME_None;
	FName ActionRowName = NAME_None;
	const FMVActionRow* ActionRow = FindActionRow(ActionRowHandle, ActionTableName, ActionRowName);
	if (!ActionRow)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row handle transition was not resolved. Table=%s, RowName=%s."),
			*GetNameSafe(ActionRowHandle.DataTable),
			*ActionRowHandle.RowName.ToString());
		return false;
	}

	if (IsActionRunning())
	{
		return TryOverrideActiveAction(
			ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain, PlayRateMultiplier, BlendOutTime);
	}

	return TryStartResolvedAction(ActionTableName, ActionRowName, *ActionRow, StartSection, ActionDomain, PlayRateMultiplier);
}

bool UMVActionComponent::TryOverrideActiveAction(
	const FName ActionTableName,
	const FName ActionRowName,
	const FMVActionRow& ActionRow,
	const FName StartSection,
	const EMVActionDomain ActionDomain,
	const float PlayRateMultiplier,
	const float FallbackBlendOutTime)
{
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	UAnimMontage* PreviousMontage = ActiveActionMontage;
	const UAnimMontage* NextMontage = ResolveActionRowMontage(ActionTableName, ActionRowName, ActionRow);

	// 같은 슬롯 그룹이면 Montage_Play가 이전 몽타주를 새 몽타주의 블렌드 인에 맞춰 내보낸다.
	// 여기서 먼저 멈추면 두 블렌드 사이에 슬롯 가중치가 비어 로코모션이 섞이므로 액션 상태만 종료한다.
	const bool bCrossfade = AnimInstance && PreviousMontage && NextMontage
		&& PreviousMontage->GetGroupName() == NextMontage->GetGroupName();
	if (!bCrossfade)
	{
		CancelActiveAction(FallbackBlendOutTime);
		return TryStartResolvedAction(ActionTableName, ActionRowName, ActionRow, StartSection, ActionDomain, PlayRateMultiplier);
	}

	FinishActiveAction(true);
	const bool bStarted = TryStartResolvedAction(
		ActionTableName, ActionRowName, ActionRow, StartSection, ActionDomain, PlayRateMultiplier);
	if (!bStarted && AnimInstance->Montage_IsPlaying(PreviousMontage))
	{
		// 새 액션이 시작되지 않으면 추적이 끝난 이전 몽타주가 남지 않게 기존 취소와 같은 방식으로 내보낸다.
		AnimInstance->Montage_Stop(FMath::Max(0.0f, FallbackBlendOutTime), PreviousMontage);
	}
	return bStarted;
}

bool UMVActionComponent::TryReplaceActiveActionFromRowHandle(const FDataTableRowHandle ReplacementRowHandle)
{
	if (ActionBeingReplacedId != INDEX_NONE)
	{
		return false;
	}

	const int32 PreviousActionId = GetActiveActionInstanceId();
	if (PreviousActionId == INDEX_NONE)
	{
		return TryTransitionActionFromRowHandle(ReplacementRowHandle);
	}

	const UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	const FName PreviousSection = AnimInstance
		? AnimInstance->Montage_GetCurrentSection(ActiveActionMontage) : NAME_None;
	const bool bPreviousActionRestrictedLocomotion = IsActiveActionLocomotionRestricted();

	bool bStarted;
	{
		TGuardValue<int32> ReplacementGuard(ActionBeingReplacedId, PreviousActionId);
		bStarted = TryTransitionActionFromRowHandle(ReplacementRowHandle)
			&& GetActiveActionRowName() == ReplacementRowHandle.RowName;
	}

	if (bStarted && bPreviousActionRestrictedLocomotion)
	{
		SetActiveActionLocomotionRestricted(GetActiveActionInstanceId(), true);
	}
	OnActiveActionReplacementFinished.Broadcast(PreviousActionId, PreviousSection, bStarted);
	return bStarted;
}

bool UMVActionComponent::IsActionReplacementInProgress(const int32 ActionInstanceId) const
{
	return ActionInstanceId != INDEX_NONE && ActionBeingReplacedId == ActionInstanceId;
}

void UMVActionComponent::FinishActiveAction(bool bInterrupted)
{
	if (!IsActionRunning())
	{
		return;
	}

	const FName FinishedActionTableName = ActiveActionTableName;
	const FName FinishedActionRowName = ActiveActionRowName;
	ActiveActionTableName = NAME_None;
	ActiveActionRowName = NAME_None;
	ActiveActionMontage = nullptr;
	ActiveActionDomain = EMVActionDomain::None;
	ActiveActionInstanceId = INDEX_NONE;
	bActiveActionCanBeInterrupted = true;
	bActiveActionLocomotionRestricted = false;

	// Reset any input-related state owned by InputManager
	if (AActor* Owner = GetOwner())
	{
		if (UMVInputManagerComponent* InputManager =
			Owner->FindComponentByClass<UMVInputManagerComponent>())
		{
			InputManager->ResetNotifyState();
		}
	}

	OnActionEnded.Broadcast(FinishedActionTableName, FinishedActionRowName, bInterrupted);
}

void UMVActionComponent::CompleteActiveAction()
{
	FinishActiveAction(false);
}

void UMVActionComponent::CancelActiveAction(const float BlendOutTime)
{
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	UAnimMontage* MontageToStop = ActiveActionMontage;

	FinishActiveAction(true);

	if (AnimInstance && MontageToStop)
	{
		AnimInstance->Montage_Stop(FMath::Max(0.0f, BlendOutTime), MontageToStop);
	}
}

void UMVActionComponent::SetActiveActionLocomotionRestricted(const int32 ActionInstanceId, const bool bRestricted)
{
	if (IsActionRunning() && ActiveActionInstanceId == ActionInstanceId)
	{
		bActiveActionLocomotionRestricted = bRestricted;
	}
}

bool UMVActionComponent::IsActionRunning() const
{
	return ActiveActionMontage != nullptr;
}

bool UMVActionComponent::CanInterruptActiveAction() const
{
	return !IsActionRunning() || bActiveActionCanBeInterrupted;
}

FName UMVActionComponent::GetActiveActionTableName() const
{
	return ActiveActionTableName;
}

FName UMVActionComponent::GetActiveActionRowName() const
{
	return ActiveActionRowName;
}

int32 UMVActionComponent::GetActiveActionInstanceId() const
{
	return ActiveActionInstanceId;
}

EMVActionDomain UMVActionComponent::GetActiveActionDomain() const
{
	return ActiveActionDomain;
}

UAnimMontage* UMVActionComponent::GetActiveActionMontage() const
{
	return ActiveActionMontage;
}

bool UMVActionComponent::TryJumpActiveActionSection(const FName SectionName)
{
	if (SectionName.IsNone() || !IsActionRunning())
	{
		return false;
	}

	UAnimMontage* Montage = ActiveActionMontage.Get();
	UAnimInstance* AnimInstance = GetOwnerAnimInstance();
	if (!Montage || !AnimInstance || !AnimInstance->Montage_IsPlaying(Montage))
	{
		return false;
	}

	if (!Montage->IsValidSectionName(SectionName))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Active action montage '%s' has no section '%s'. Table=%s, RowName=%s."),
			*Montage->GetName(),
			*SectionName.ToString(),
			*ActiveActionTableName.ToString(),
			*ActiveActionRowName.ToString());
		return false;
	}

	AnimInstance->Montage_JumpToSection(SectionName, Montage);
	return true;
}

const FMVActionRow* UMVActionComponent::FindActionRow(
	const FName ActionTableName,
	const FName ActionRowName) const
{
	const UMVTableManager* TableManager = UMVTableManager::Get(this);
	if (!TableManager)
	{
		UE_LOG(LogMVActionComponent, Warning, TEXT("TableManager is not available."));
		return nullptr;
	}

	if (ActionTableName.IsNone() || ActionRowName.IsNone())
	{
		return nullptr;
	}

	const UDataTable* DataTable = TableManager->FindDataTable(ActionTableName);
	if (!DataTable)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action table is not loaded in manifest: %s."),
			*ActionTableName.ToString());
		return nullptr;
	}

	if (!DataTable->GetRowStruct() || !DataTable->GetRowStruct()->IsChildOf(FMVActionRow::StaticStruct()))
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action table '%s' row struct is '%s', expected MVActionRow or child."),
			*ActionTableName.ToString(),
			DataTable->GetRowStruct() ? *DataTable->GetRowStruct()->GetName() : TEXT("None"));
		return nullptr;
	}

	const FMVActionRow* ActionRow = TableManager->FindRow<FMVActionRow>(ActionTableName, ActionRowName.ToString());
	if (!ActionRow || !ActionRow->bEnabled)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row '%s' was not found or disabled in table '%s'."),
			*ActionRowName.ToString(),
			*ActionTableName.ToString());
		return nullptr;
	}

	return ActionRow;
}

const FMVActionRow* UMVActionComponent::FindActionRow(
	const FDataTableRowHandle ActionRowHandle,
	FName& OutActionTableName,
	FName& OutActionRowName) const
{
	OutActionTableName = MVActionTableNameFromDataTable(ActionRowHandle.DataTable);
	OutActionRowName = ActionRowHandle.RowName;
	if (!ActionRowHandle.DataTable || ActionRowHandle.RowName.IsNone())
	{
		return nullptr;
	}

	if (!ActionRowHandle.DataTable->GetRowStruct()
		|| !ActionRowHandle.DataTable->GetRowStruct()->IsChildOf(FMVActionRow::StaticStruct()))
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row handle table '%s' row struct is '%s', expected MVActionRow or child."),
			*GetNameSafe(ActionRowHandle.DataTable),
			ActionRowHandle.DataTable->GetRowStruct() ? *ActionRowHandle.DataTable->GetRowStruct()->GetName() : TEXT("None"));
		return nullptr;
	}

	const FMVActionRow* ActionRow = ActionRowHandle.DataTable->FindRow<FMVActionRow>(
		ActionRowHandle.RowName,
		TEXT("MVActionComponent"),
		false);
	if (!ActionRow || !ActionRow->bEnabled)
	{
		UE_LOG(
			LogMVActionComponent,
			Warning,
			TEXT("Action row handle row '%s' was not found or disabled in table '%s'."),
			*ActionRowHandle.RowName.ToString(),
			*GetNameSafe(ActionRowHandle.DataTable));
		return nullptr;
	}

	return ActionRow;
}

UAnimInstance* UMVActionComponent::GetOwnerAnimInstance() const
{
	const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
	const USkeletalMeshComponent* MeshComponent = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
	return MeshComponent ? MeshComponent->GetAnimInstance() : nullptr;
}

UAnimMontage* UMVActionComponent::ResolveActionRowMontage(
	const FName ActionTableName,
	const FName ActionRowName,
	const FMVActionRow& ActionRow) const
{
	if (!ActionRow.Montage.IsValid())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Action table '%s' row '%s' has no Montage path."),
			*ActionTableName.ToString(),
			*ActionRowName.ToString());
		return nullptr;
	}

	UObject* MontageObject = ActionRow.Montage.TryLoad();
	UAnimMontage* Montage = Cast<UAnimMontage>(MontageObject);
	if (!Montage)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Action table '%s' row '%s' Montage path is not an AnimMontage: %s"),
			*ActionTableName.ToString(),
			*ActionRowName.ToString(),
			*ActionRow.Montage.ToString());
	}

	return Montage;
}

void UMVActionComponent::HandleActionMontageEnded(
	UAnimMontage* Montage,
	bool bInterrupted,
	const int32 ActionInstanceId)
{
	if (ActionInstanceId != ActiveActionInstanceId || Montage != ActiveActionMontage)
	{
		return;
	}

	FinishActiveAction(bInterrupted);
}
