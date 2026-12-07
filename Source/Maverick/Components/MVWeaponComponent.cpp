#include "Components/MVWeaponComponent.h"

#include "Combat/Common/MVAbilityBase.h"
#include "Misc/ScopeExit.h"
#include "MVActionComponent.h"
#include "Components/MVInputManagerComponent.h"
#include "Components/MVInventoryComponent.h"
#include "Character/MVCharacterBase.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "System/MVWorldStateSubsystem.h"
#include "Tags/MVGameplayTags.h"
#include "Tables/MVSkillDataTableColumn.h"
#include "Weapon/Skill/MVSkillSelectionData.h"

namespace
{
constexpr const TCHAR* MVWeaponTraceStartSocketName = TEXT("Trace_Start");
constexpr const TCHAR* MVWeaponTraceEndSocketName = TEXT("Trace_End");
constexpr const TCHAR* MVWeaponTraceLeftSocketName = TEXT("Trace_Left");
constexpr const TCHAR* MVWeaponTraceRightSocketName = TEXT("Trace_Right");

TArray<FName> MVWeaponMakeRequiredTraceSocketNames()
{
	return {
		FName(MVWeaponTraceStartSocketName),
		FName(MVWeaponTraceEndSocketName),
		FName(MVWeaponTraceLeftSocketName),
		FName(MVWeaponTraceRightSocketName)
	};
}
}

UMVWeaponComponent::UMVWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	BareHandWeapon.ItemTag = MVGameplayTags::Item_Weapon_BareHand;
	BareHandWeapon.DisplayName = NSLOCTEXT("MaverickWeapon", "BareHandDisplayName", "Bare Hand");
	BareHandWeapon.EquippedStyle = EMVEquippedStyle::BareHand;
	BareHandWeapon.AttackPower = 0.0f;
	BareHandWeapon.RangeType = EMVWeaponRangeType::Melee;
	BareHandWeapon.AttachSocketName = TEXT("hand_r_socket");

	

}

void UMVWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	Inventory = GetOwner() ? GetOwner()->FindComponentByClass<UMVInventoryComponent>() : nullptr;
	if (Inventory)
	{
		Inventory->WeaponOwner = this;
	}
	EnsureQuickSlotStorage();

	for (UMVWeaponSkillMap* OneSkillMap : WeaponSkillMaps)
	{
		if (!OneSkillMap)
		{
			UE_LOG(LogTemp, Warning, TEXT("WeaponSkillMaps contains a null skill map. Owner=%s."), *GetNameSafe(GetOwner()));
			continue;
		}

		if (SkillBlueprint.Contains(OneSkillMap->WeaponStyle))
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("Duplicate weapon skill map style ignored. Owner=%s Style=%d SkillMap=%s."),
				*GetNameSafe(GetOwner()),
				static_cast<int32>(OneSkillMap->WeaponStyle),
				*GetNameSafe(OneSkillMap));
			continue;
		}

		// Creating Search Map along with WeaponSkillMaps for each WeaponStyle
		SkillBlueprint.Add(OneSkillMap->WeaponStyle, OneSkillMap);

		// Initialize SkillTreeStates for each WeaponStyle
		FMVSkillTreeState NewState;
		NewState.EquippedStyle = OneSkillMap->WeaponStyle;
		SkillTreeStates.Add(OneSkillMap->WeaponStyle, NewState);
	}

	InitializeWeaponProgress();

	if (const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner()))
	{
		if (UMVInputManagerComponent* InputManager = OwnerCharacter->InputManagerComponent)
		{
			InputManager->RegisterActionInputHandler(this, MVActionInputHandlerPriorities::Weapon);
		}
	}
}

void UMVWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Inventory && Inventory->WeaponOwner.Get() == this)
	{
		Inventory->WeaponOwner.Reset();
	}
	if (UMVWorldStateSubsystem* State = WeaponSaveState.Get())
	{
		State->OnWorldStateLoaded.RemoveDynamic(this, &ThisClass::HandleWeaponSaveLoaded);
		WeaponSaveState.Reset();
	}
	if (const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner()))
	{
		if (UMVInputManagerComponent* InputManager = OwnerCharacter->InputManagerComponent)
		{
			InputManager->UnregisterActionInputHandler(this);
		}
	}
	
	Super::EndPlay(EndPlayReason);
}

bool UMVWeaponComponent::CycleWeapon()
{
	const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
	if (OwnerCharacter && OwnerCharacter->ActionComponent && OwnerCharacter->ActionComponent->IsActionRunning())
	{
		return false;
	}

	const int32 QuickSlotCount = QuickSlotWeaponTags.Num();
	if (QuickSlotCount == 0)
	{
		return false;
	}

	int32 CurrentIndex = ActiveQuickSlotIndex;
	if (!QuickSlotWeaponTags.IsValidIndex(CurrentIndex))
	{
		CurrentIndex = FindQuickSlotIndexForItemTag(CurrentWeaponState.ItemTag);
	}

	const int32 NextIndex = QuickSlotWeaponTags.IsValidIndex(CurrentIndex)
		? (CurrentIndex + 1) % QuickSlotCount
		: 0;
	const FGameplayTag& NextWeaponTag = QuickSlotWeaponTags[NextIndex];
	if (!NextWeaponTag.IsValid())
	{
		const bool bSlotChanged = ActiveQuickSlotIndex != NextIndex;
		ActiveQuickSlotIndex = NextIndex;
		if (CurrentWeaponState.ItemTag.MatchesTagExact(BareHandWeapon.ItemTag))
		{
			if (bSlotChanged)
			{
				StoreWeaponProgress();
			}
			return false;
		}

		EquipBareHand();
		StoreWeaponProgress();
		return true;
	}

	if (NextWeaponTag.MatchesTagExact(CurrentWeaponState.ItemTag))
	{
		if (ActiveQuickSlotIndex != NextIndex)
		{
			ActiveQuickSlotIndex = NextIndex;
			StoreWeaponProgress();
		}
		return false;
	}

	if (!EquipQuickSlotWeapon(NextIndex))
	{
		return false;
	}
	StoreWeaponProgress();
	return true;
}

bool UMVWeaponComponent::AcquireWeapon(const FDataTableRowHandle& WeaponRowHandle)
{
	return Inventory && Inventory->TryAddWeapon(WeaponRowHandle);
}

bool UMVWeaponComponent::DiscardWeapon(const FGameplayTag WeaponTag)
{
	return IsWeaponOwned(WeaponTag) && Inventory->TryRemoveItem(WeaponTag);
}

bool UMVWeaponComponent::CanRemoveOwnedWeapon() const
{
	const auto* Character = Cast<AMVCharacterBase>(GetOwner());
	return !Character || !Character->ActionComponent || !Character->ActionComponent->IsActionRunning();
}

void UMVWeaponComponent::HandleInventoryItemChanged(const FGameplayTag ItemTag, const bool bWeapon)
{
	bool bSlotsChanged = false;
	bool bWasEquipped = false;
	if (bWeapon && Inventory->GetItemCount(ItemTag) == 0)
	{
		for (FGameplayTag& Slot : QuickSlotWeaponTags)
		{
			if (Slot == ItemTag)
			{
				Slot = FGameplayTag();
				bSlotsChanged = true;
			}
		}
		bWasEquipped = CurrentWeaponState.ItemTag == ItemTag;
		if (bWasEquipped)
		{
			EquipBareHand(false, false);
		}
	}

	StoreWeaponProgress();
	if (bWasEquipped)
	{
		OnEquippedWeaponChanged.Broadcast(CurrentWeaponState);
	}
	if (bSlotsChanged)
	{
		OnQuickSlotsChanged.Broadcast();
	}
	if (bWeapon)
	{
		OnOwnedWeaponsChanged.Broadcast();
	}
}

bool UMVWeaponComponent::ChangeRestPointQuickSlot(
	const int32 SlotIndex, const FGameplayTag ExpectedWeapon, const FGameplayTag WeaponTag, bool& bSaved)
{
	bSaved = false;
	if (bRestoringWeaponProgress || !CanRemoveOwnedWeapon() || !QuickSlotWeaponTags.IsValidIndex(SlotIndex)
		|| QuickSlotWeaponTags[SlotIndex] != ExpectedWeapon || WeaponTag == ExpectedWeapon)
	{
		return false;
	}

	FMVEquippedWeaponState NewState;
	if (WeaponTag.IsValid())
	{
		if (FindQuickSlotIndexForItemTag(WeaponTag) != INDEX_NONE)
		{
			return false;
		}
		const FDataTableRowHandle Handle = FindOwnedWeaponRow(WeaponTag);
		const auto* Row = Handle.IsNull() ? nullptr : ResolveWeaponRow(Handle, TEXT("Rest point weapon slots"));
		if (!Row || Row->ItemTag != WeaponTag)
		{
			return false;
		}
		NewState = MakeStateFromWeaponRow(*Row);
		if (!CanEquipWeaponState(NewState))
		{
			return false;
		}
	}

	QuickSlotWeaponTags[SlotIndex] = WeaponTag;
	const bool bActiveSlot = ActiveQuickSlotIndex == SlotIndex;
	if (bActiveSlot)
	{
		if (WeaponTag.IsValid())
		{
			ApplyEquippedWeaponState(NewState, false, false);
		}
		else
		{
			EquipBareHand(false, false);
		}
	}

	bSaved = StoreWeaponProgress(true) == EMVSkillSelectionSaveStatus::Saved;
	if (bActiveSlot)
	{
		OnEquippedWeaponChanged.Broadcast(CurrentWeaponState);
	}
	OnQuickSlotsChanged.Broadcast();
	return true;
}

bool UMVWeaponComponent::EquipQuickSlotWeapon(const int32 SlotIndex)
{
	if (!QuickSlotWeaponTags.IsValidIndex(SlotIndex) || !QuickSlotWeaponTags[SlotIndex].IsValid())
	{
		return false;
	}

	return TryEquipWeaponTag(QuickSlotWeaponTags[SlotIndex], SlotIndex);
}

bool UMVWeaponComponent::TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput,
	bool bHasMovementInput)
{
	if (!ActionInputTag.MatchesTagExact(MVGameplayTags::Action_Input_WeaponSwap))
	{
		return false;
	}
	
	CycleWeapon();
	
	return true;
}

TMap<FGameplayTag, FDataTableRowHandle> UMVWeaponComponent::GetOwnedWeapons() const
{
	TMap<FGameplayTag, FDataTableRowHandle> Weapons;
	if (Inventory)
	{
		for (const auto& Item : Inventory->GetItems())
		{
			const FDataTableRowHandle Row = Inventory->FindWeaponDefinition(Item.Key);
			if (!Row.IsNull())
			{
				Weapons.Add(Item.Key, Row);
			}
		}
	}
	return Weapons;
}

FDataTableRowHandle UMVWeaponComponent::FindOwnedWeaponRow(const FGameplayTag WeaponTag) const
{
	return Inventory ? Inventory->FindOwnedWeaponRow(WeaponTag) : FDataTableRowHandle();
}

bool UMVWeaponComponent::IsWeaponOwned(const FGameplayTag WeaponTag) const
{
	return !FindOwnedWeaponRow(WeaponTag).IsNull();
}

TArray<FGameplayTag> UMVWeaponComponent::GetQuickSlotWeapons() const
{
	return QuickSlotWeaponTags;
}

int32 UMVWeaponComponent::GetActiveQuickSlotIndex() const
{
	return ActiveQuickSlotIndex;
}

FMVEquippedWeaponState UMVWeaponComponent::GetEquippedWeaponState() const
{
	return CurrentWeaponState;
}

FMVWeaponHitSnapshot UMVWeaponComponent::CaptureWeaponHitSnapshot() const
{
	return MakeHitSnapshotFromState(CurrentWeaponState);
}

float UMVWeaponComponent::GetEquippedWeaponAttackPower() const
{
	return FMath::Max(0.0f, CurrentWeaponState.AttackPower);
}

EMVEquippedStyle UMVWeaponComponent::GetEquippedStyle() const
{
	return CurrentWeaponState.EquippedStyle;
}

EMVWeaponRangeType UMVWeaponComponent::GetWeaponRangeType() const
{
	return CurrentWeaponState.RangeType;
}

bool UMVWeaponComponent::GetWeaponSkillState(EMVEquippedStyle EquippedStyle, FMVSkillTreeState& Output) const
{
	const FMVSkillTreeState* Result = SkillTreeStates.Find(EquippedStyle);
	if(Result)
	{
		Output = *Result;
		return true;
	}

	Output = FMVSkillTreeState();
	return false;
}

bool UMVWeaponComponent::GetSkillTree(EMVEquippedStyle EquippedStyle, UMVWeaponSkillMap*& Output) const
{
	const TObjectPtr<UMVWeaponSkillMap>* Result = SkillBlueprint.Find(EquippedStyle);

	if(Result && *Result)
	{
		Output = Result->Get();
		return true;
	}

	Output = nullptr;
	return false;
}

bool UMVWeaponComponent::GetBasicAttackRow(
	const EMVEquippedStyle EquippedStyle,
	const EMVCombatActionTypes ActionType,
	FDataTableRowHandle& Output) const
{
	const TObjectPtr<UMVWeaponSkillMap>* SkillMap = SkillBlueprint.Find(EquippedStyle);
	if (!SkillMap || !*SkillMap)
	{
		Output = FDataTableRowHandle();
		return false;
	}

	return SkillMap->Get()->GetBasicAttackRow(ActionType, Output);
}

// Return Type is Copy TMap. But the number's of element is small and value is FDataTableRowHandle which is small struct. So Copying is not expensive. 
const TMap<EMVSkillSlot, FDataTableRowHandle> UMVWeaponComponent::GetEquippedSkill(EMVEquippedStyle EquippedStyle) const
{
	FMVSkillTreeState State;
	TMap<EMVSkillSlot, FDataTableRowHandle> Result;
	EMVEquippedStyle StyleToCheck;
	
	// If EquippedStyle is None, use the current weapon's equipped style to get the skill tree state.
	if(EquippedStyle == EMVEquippedStyle::None)
	{
		StyleToCheck = CurrentWeaponState.EquippedStyle;
	}
	else
	{
		StyleToCheck = EquippedStyle;
	}
	
	if (GetWeaponSkillState(StyleToCheck, State))
	{
		Result = State.EquippedSkill;
		Result.Remove(EMVSkillSlot::PassiveSkill);
		if (StyleToCheck == CurrentWeaponState.EquippedStyle)
		{
			FDataTableRowHandle PassiveRow;
			if (GetEquippedWeaponPassiveRow(PassiveRow))
			{
				Result.Add(EMVSkillSlot::PassiveSkill, PassiveRow);
			}
		}
	}
	
	// If the skill tree state is not found, return an empty map
	return Result;
}

bool UMVWeaponComponent::GetEquippedSkillRow(
	const EMVEquippedStyle EquippedStyle,
	const EMVSkillSlot SkillSlot,
	FDataTableRowHandle& Output) const
{
	if (SkillSlot == EMVSkillSlot::PassiveSkill)
	{
		if (EquippedStyle == CurrentWeaponState.EquippedStyle)
		{
			return GetEquippedWeaponPassiveRow(Output);
		}
		Output = FDataTableRowHandle();
		return false;
	}

	const FMVSkillTreeState* SkillTreeState = SkillTreeStates.Find(EquippedStyle);
	const FDataTableRowHandle* RowHandle = SkillTreeState
		? SkillTreeState->EquippedSkill.Find(SkillSlot)
		: nullptr;
	if (!RowHandle || !RowHandle->DataTable || RowHandle->RowName.IsNone())
	{
		Output = FDataTableRowHandle();
		return false;
	}

	Output = *RowHandle;
	return true;
}

bool UMVWeaponComponent::UnlockSkill(EMVEquippedStyle EquippedStyle, FDataTableRowHandle RowHandle)
{
	if (!RowHandle.DataTable || RowHandle.RowName.IsNone())
	{
		return false;
	}

	TObjectPtr<UMVWeaponSkillMap>* SkillMapPtr = SkillBlueprint.Find(EquippedStyle);
	
	// If the skill map is not found for the given equipped style, return false
	if(SkillMapPtr == nullptr || *SkillMapPtr == nullptr)
	{
		return false;
	}
	
	EMVSkillSlot SkillSlot = SkillMapPtr->Get()->FindSkillSlot(RowHandle);
	
	// If the skill slot is NONE, it means the skill is not found in the skill map for the given equipped style
	if(SkillSlot == EMVSkillSlot::NONE)
	{
		return false;
	}
	if (SkillSlot == EMVSkillSlot::PassiveSkill)
	{
		const FMVWeaponSkillMapData* PassiveEntry = SkillMapPtr->Get()->PassiveSkill.Find(
			FMVWeaponSkillMapData(RowHandle));
		if (!PassiveEntry || PassiveEntry->PassiveWeaponTypes.IsEmpty()
			|| !IsValidPassiveCandidateRow(RowHandle))
		{
			return false;
		}
	}

	// If the skill is already unlocked, return false
	FMVSkillTreeState* SkillTreeStatePtr = SkillTreeStates.Find(EquippedStyle);
	if (SkillTreeStatePtr == nullptr || SkillTreeStatePtr->UnlockedSkills.Contains(FMVHashDataTableRowHandle(RowHandle)))
	{
		return false;
	}

	const int32 RequiredPoints = SkillMapPtr->Get()->GetRequiredPointsForSkill(RowHandle);
	const int32 SkillCost = FMath::Max(0, RequiredPoints);
	if (CurrentSkillPoints < SkillCost)
	{
		return false;
	}

	SkillTreeStatePtr->UnlockedSkills.Add(FMVHashDataTableRowHandle(RowHandle));
	CurrentSkillPoints -= SkillCost;
	StoreWeaponProgress();
	if (SkillSlot == EMVSkillSlot::PassiveSkill)
	{
		OnPassiveOptionsChanged.Broadcast();
	}

	return true;
}

bool UMVWeaponComponent::EquipSkill(EMVEquippedStyle EquippedStyle, FDataTableRowHandle RowHandle)
{
	if (!RowHandle.DataTable || RowHandle.RowName.IsNone())
	{
		return false;
	}

	TObjectPtr<UMVWeaponSkillMap>* SkillMapPtr = SkillBlueprint.Find(EquippedStyle);

	// If the skill map is not found for the given equipped style, return false
	if (SkillMapPtr == nullptr || *SkillMapPtr == nullptr)
	{
		return false;
	}

	EMVSkillSlot SkillSlot = SkillMapPtr->Get()->FindSkillSlot(RowHandle);

	// If the skill slot is NONE, it means the skill is not found in the skill map for the given equipped style
	if (SkillSlot == EMVSkillSlot::NONE)
	{
		return false;
	}

	// Check if the skill is unlocked before equipping
	FMVSkillTreeState* SkillTreeStatePtr = SkillTreeStates.Find(EquippedStyle);
	if (SkillTreeStatePtr == nullptr
		|| !SkillTreeStatePtr->UnlockedSkills.Contains(FMVHashDataTableRowHandle(RowHandle)))
	{
		return false;
	}

	if (SkillSlot == EMVSkillSlot::PassiveSkill)
	{
		return EquippedStyle == CurrentWeaponState.EquippedStyle
			&& SelectPassive(CurrentWeaponState.WeaponTypeTag, RowHandle);
	}

	const auto Result = TryEquipActiveSkill(EquippedStyle, SkillSlot, RowHandle);
	return Result == EMVSkillSelectionStatus::Changed || Result == EMVSkillSelectionStatus::Unchanged;
}

TArray<FMVPassiveSkillCandidate> UMVWeaponComponent::GetPassiveCandidates(const FGameplayTag WeaponTypeTag) const
{
	TArray<FMVPassiveSkillCandidate> Result;
	EMVEquippedStyle WeaponStyle;
	if (!ResolveOwnedWeaponTypeStyle(WeaponTypeTag, WeaponStyle))
	{
		return Result;
	}

	const TObjectPtr<UMVWeaponSkillMap>* SkillMap = SkillBlueprint.Find(WeaponStyle);
	const FMVSkillTreeState* SkillState = SkillTreeStates.Find(WeaponStyle);
	if (!SkillMap || !*SkillMap || !SkillState)
	{
		return Result;
	}

	for (const FMVWeaponSkillMapData& Entry : (*SkillMap)->PassiveSkill)
	{
		const FDataTableRowHandle& RowHandle = Entry.SkillRowHandle.RowHandle;
		if (!Entry.PassiveWeaponTypes.HasTagExact(WeaponTypeTag)
			|| !IsValidPassiveCandidateRow(RowHandle))
		{
			continue;
		}

		FMVPassiveSkillCandidate Candidate;
		Candidate.SkillRowHandle = RowHandle;
		Candidate.RequiredPoints = FMath::Max(0, Entry.RequiredPoints);
		Candidate.bUnlocked = SkillState->UnlockedSkills.Contains(FMVHashDataTableRowHandle(RowHandle));
		Result.Add(Candidate);
	}

	Result.Sort([](const FMVPassiveSkillCandidate& A, const FMVPassiveSkillCandidate& B)
	{
		const FString ATable = A.SkillRowHandle.DataTable.Get()->GetPathName();
		const FString BTable = B.SkillRowHandle.DataTable.Get()->GetPathName();
		return ATable == BTable
			? A.SkillRowHandle.RowName.LexicalLess(B.SkillRowHandle.RowName)
			: ATable < BTable;
	});
	return Result;
}

bool UMVWeaponComponent::GetSelectedPassive(
	const FGameplayTag WeaponTypeTag,
	FDataTableRowHandle& Output) const
{
	const FDataTableRowHandle* Selected = SelectedPassiveByWeaponType.Find(WeaponTypeTag);
	if (!Selected || !Selected->DataTable || Selected->RowName.IsNone())
	{
		Output = FDataTableRowHandle();
		return false;
	}
	Output = *Selected;
	return true;
}

bool UMVWeaponComponent::GetEquippedWeaponPassiveRow(FDataTableRowHandle& Output) const
{
	if (!CurrentWeaponState.bValid)
	{
		Output = FDataTableRowHandle();
		return false;
	}
	return GetSelectedPassive(CurrentWeaponState.WeaponTypeTag, Output);
}

bool UMVWeaponComponent::SelectPassive(
	const FGameplayTag WeaponTypeTag,
	const FDataTableRowHandle RowHandle)
{
	const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
	const bool bActionRunning = OwnerCharacter && OwnerCharacter->ActionComponent
		&& OwnerCharacter->ActionComponent->IsActionRunning();
	if (bActionRunning)
	{
		return false;
	}

	const TArray<FMVPassiveSkillCandidate> Candidates = GetPassiveCandidates(WeaponTypeTag);
	for (const FMVPassiveSkillCandidate& Candidate : Candidates)
	{
		if (Candidate.SkillRowHandle == RowHandle && Candidate.bUnlocked)
		{
			const FDataTableRowHandle* Previous = SelectedPassiveByWeaponType.Find(WeaponTypeTag);
			const bool bChanged = !Previous || *Previous != RowHandle;
			ON_SCOPE_EXIT
			{
				if (bChanged)
				{
					StoreWeaponProgress(true);
					EMVEquippedStyle Style;
					if (ResolveOwnedWeaponTypeStyle(WeaponTypeTag, Style)) BroadcastSkillSelectionChanged(Style, EMVSkillSlot::PassiveSkill, WeaponTypeTag);
				}
				OnPassiveOptionsChanged.Broadcast();
			};
			SelectedPassiveByWeaponType.Add(WeaponTypeTag, RowHandle);
			if (CurrentWeaponState.bValid
				&& CurrentWeaponState.WeaponTypeTag.MatchesTagExact(WeaponTypeTag))
			{
				RefreshOwnerCombatSkillSlot(EMVSkillSlot::PassiveSkill);
				const UMVCombatComponent* CombatComponent = GetOwner()
					? GetOwner()->FindComponentByClass<UMVCombatComponent>() : nullptr;
				const UMVAbilityBase* ActivePassive = CombatComponent
					? CombatComponent->GetActivePassiveSkill() : nullptr;
				return IsValid(ActivePassive)
					&& ActivePassive->bAbilityActive
					&& CombatComponent->GetActivePassiveSkillRowHandle() == RowHandle;
			}
			return true;
		}
	}
	return false;
}

bool UMVWeaponComponent::ClearSelectedPassive(const FGameplayTag WeaponTypeTag)
{
	const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
	if (OwnerCharacter && OwnerCharacter->ActionComponent
		&& OwnerCharacter->ActionComponent->IsActionRunning())
	{
		return false;
	}
	if (!WeaponTypeTag.IsValid() || SelectedPassiveByWeaponType.Remove(WeaponTypeTag) == 0)
	{
		return false;
	}
	ON_SCOPE_EXIT
	{
		StoreWeaponProgress(true);
		EMVEquippedStyle Style;
		if (ResolveOwnedWeaponTypeStyle(WeaponTypeTag, Style)) BroadcastSkillSelectionChanged(Style, EMVSkillSlot::PassiveSkill, WeaponTypeTag);
		OnPassiveOptionsChanged.Broadcast();
	};
	if (CurrentWeaponState.bValid
		&& CurrentWeaponState.WeaponTypeTag.MatchesTagExact(WeaponTypeTag))
	{
		RefreshOwnerCombatSkillSlot(EMVSkillSlot::PassiveSkill);
	}
	return true;
}

bool UMVWeaponComponent::ResolveOwnedWeaponTypeStyle(
	const FGameplayTag WeaponTypeTag,
	EMVEquippedStyle& OutputStyle) const
{
	if (!WeaponTypeTag.IsValid())
	{
		return false;
	}

	bool bFound = false;
	const auto ConsiderWeapon = [&WeaponTypeTag, &OutputStyle, &bFound](
		const FGameplayTag& CandidateType, const EMVEquippedStyle CandidateStyle)
	{
		if (!CandidateType.MatchesTagExact(WeaponTypeTag))
		{
			return true;
		}
		if (bFound && OutputStyle != CandidateStyle)
		{
			return false;
		}
		OutputStyle = CandidateStyle;
		bFound = true;
		return true;
	};

	if (CurrentWeaponState.bValid
		&& !ConsiderWeapon(CurrentWeaponState.WeaponTypeTag, CurrentWeaponState.EquippedStyle))
	{
		return false;
	}
	if (!ConsiderWeapon(BareHandWeapon.WeaponTypeTag, BareHandWeapon.EquippedStyle))
	{
		return false;
	}
	for (const TPair<FGameplayTag, FDataTableRowHandle>& OwnedWeapon : GetOwnedWeapons())
	{
		const FMVWeaponTableRow* Row = ResolveWeaponRow(
			OwnedWeapon.Value, TEXT("UMVWeaponComponent::ResolveOwnedWeaponTypeStyle"));
		if (Row && !ConsiderWeapon(Row->WeaponTypeTag, Row->EquippedStyle))
		{
			return false;
		}
	}
	return bFound;
}

bool UMVWeaponComponent::IsValidPassiveCandidateRow(const FDataTableRowHandle& RowHandle) const
{
	if (!RowHandle.DataTable || RowHandle.RowName.IsNone()
		|| !RowHandle.DataTable->GetRowStruct()
		|| !RowHandle.DataTable->GetRowStruct()->IsChildOf(FMVSkillDataTableColumn::StaticStruct()))
	{
		return false;
	}
	const FMVSkillDataTableColumn* SkillData = RowHandle.DataTable->FindRow<FMVSkillDataTableColumn>(
		RowHandle.RowName, TEXT("UMVWeaponComponent::IsValidPassiveCandidateRow"), false);
	return SkillData && SkillData->ImplementationState == EMVSkillImplementationState::Ready && SkillData->AbilityReference
		&& FMath::IsNearlyZero(SkillData->HpCost)
		&& FMath::IsNearlyZero(SkillData->StaminaCost)
		&& FMath::IsNearlyZero(SkillData->MpCost)
		&& !SkillData->bIsChained && SkillData->NextChainName.IsNone();
}

int32 UMVWeaponComponent::GetSkillPoints() const
{
	return CurrentSkillPoints;
}

bool UMVWeaponComponent::AddSkillPoints(const int32 Points)
{
	if (Points <= 0 || Points > MAX_int32 - CurrentSkillPoints)
	{
		return false;
	}

	CurrentSkillPoints += Points;
	StoreWeaponProgress();
	return true;
}

bool UMVWeaponComponent::TryEquipWeaponTag(
	const FGameplayTag& WeaponTag, const int32 QuickSlotIndex, const bool bRefreshCombat)
{
	const FDataTableRowHandle WeaponRowHandle = FindOwnedWeaponRow(WeaponTag);
	if (WeaponRowHandle.IsNull())
	{
		return false;
	}

	const FMVWeaponTableRow* WeaponRow = ResolveWeaponRow(
		WeaponRowHandle,
		TEXT("UMVWeaponComponent::TryEquipWeaponTag"));
	if (!WeaponRow || !WeaponRow->ItemTag.MatchesTagExact(WeaponTag))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Owned weapon row no longer matches its key. Key=%s DataTable=%s Row=%s."),
			*WeaponTag.ToString(),
			*GetNameSafe(WeaponRowHandle.DataTable),
			*WeaponRowHandle.RowName.ToString());
		return false;
	}

	return TryEquipWeaponRow(*WeaponRow, QuickSlotIndex, bRefreshCombat);
}

bool UMVWeaponComponent::TryEquipWeaponRow(
	const FMVWeaponTableRow& WeaponRow, const int32 QuickSlotIndex, const bool bRefreshCombat)
{
	FMVEquippedWeaponState NewState = MakeStateFromWeaponRow(WeaponRow);
	if (!NewState.bValid || !CanEquipWeaponState(NewState))
	{
		return false;
	}

	ActiveQuickSlotIndex =
		QuickSlotWeaponTags.IsValidIndex(QuickSlotIndex)
		&& QuickSlotWeaponTags[QuickSlotIndex].MatchesTagExact(WeaponRow.ItemTag)
			? QuickSlotIndex
			: INDEX_NONE;

	ApplyEquippedWeaponState(NewState, bRefreshCombat);
	return true;
}

const FMVWeaponTableRow* UMVWeaponComponent::ResolveWeaponRow(
	const FDataTableRowHandle& RowHandle,
	const TCHAR* Context) const
{
	if (!RowHandle.DataTable || RowHandle.RowName.IsNone())
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Weapon row handle is invalid. Context=%s DataTable=%s Row=%s."),
			Context,
			*GetNameSafe(RowHandle.DataTable),
			*RowHandle.RowName.ToString());
		return nullptr;
	}

	return RowHandle.DataTable->FindRow<FMVWeaponTableRow>(
		RowHandle.RowName,
		Context,
		true);
}

int32 UMVWeaponComponent::FindQuickSlotIndexForItemTag(const FGameplayTag& ItemTag) const
{
	if (!ItemTag.IsValid())
	{
		return INDEX_NONE;
	}

	for (int32 Index = 0; Index < QuickSlotWeaponTags.Num(); ++Index)
	{
		if (QuickSlotWeaponTags[Index].MatchesTagExact(ItemTag))
		{
			return Index;
		}
	}

	return INDEX_NONE;
}

void UMVWeaponComponent::EnsureQuickSlotStorage()
{
	QuickSlotWeaponTags.SetNum(FMath::Max(0, MaxQuickSlotCount));
}

void UMVWeaponComponent::EquipBareHand(const bool bRefreshCombat, const bool bBroadcast)
{
	FMVEquippedWeaponState NewState = MakeStateFromWeaponRow(BareHandWeapon);
	NewState.bValid = true;
	ApplyEquippedWeaponState(NewState, bRefreshCombat, bBroadcast);
}

void UMVWeaponComponent::ApplyEquippedWeaponState(
	const FMVEquippedWeaponState& NewState, const bool bRefreshCombat, const bool bBroadcast)
{
	const bool bShouldRefreshCombat =
		bRefreshCombat || !CurrentWeaponState.bValid
		|| CurrentWeaponState.EquippedStyle != NewState.EquippedStyle;
	const bool bPassiveContextChanged =
		!CurrentWeaponState.bValid
		|| CurrentWeaponState.ItemTag != NewState.ItemTag
		|| CurrentWeaponState.WeaponTypeTag != NewState.WeaponTypeTag
		|| CurrentWeaponState.EquippedStyle != NewState.EquippedStyle;
	UMVStatComponent* StatComponent = bPassiveContextChanged && GetOwner()
		? GetOwner()->FindComponentByClass<UMVStatComponent>() : nullptr;
	if (IsValid(StatComponent))
	{
		StatComponent->BeginMaxHPModifierBatch();
	}
	if (bPassiveContextChanged)
	{
		if (AActor* Owner = GetOwner())
		{
			if (UMVCombatComponent* CombatComponent = Owner->FindComponentByClass<UMVCombatComponent>())
			{
				CombatComponent->ClearPassiveSkill();
			}
		}
	}

	CurrentWeaponState = NewState;
	CurrentWeaponState.AttackPower = FMath::Max(0.0f, CurrentWeaponState.AttackPower);
	CurrentWeaponState.TraceRadius = FMath::Max(0.0f, CurrentWeaponState.TraceRadius);
	CurrentWeaponState.bValid = true;

	SyncOwnerEquippedStyle();
	if (bShouldRefreshCombat)
	{
		RefreshOwnerCombatComponent();
	}
	else if (bPassiveContextChanged)
	{
		RefreshOwnerCombatSkillSlot(EMVSkillSlot::PassiveSkill);
	}
	if (IsValid(StatComponent))
	{
		StatComponent->EndMaxHPModifierBatch();
	}
	ApplyWeaponVisual();
	if (bBroadcast)
	{
		OnEquippedWeaponChanged.Broadcast(CurrentWeaponState);
	}
}

FMVEquippedWeaponState UMVWeaponComponent::MakeStateFromWeaponRow(const FMVWeaponTableRow& WeaponRow)
{
	FMVEquippedWeaponState State;
	State.ItemTag = WeaponRow.ItemTag;
	State.WeaponTypeTag = WeaponRow.WeaponTypeTag;
	State.EquippedStyle = WeaponRow.EquippedStyle;
	State.AttackPower = FMath::Max(0.0f, WeaponRow.AttackPower);
	State.WeaponPoise = FMath::Max(0.0f, WeaponRow.WeaponPoise);
	State.RangeType = WeaponRow.RangeType;
	State.WeaponMesh = WeaponRow.WeaponMesh;
	State.AttachSocketName = WeaponRow.AttachSocketName;
	State.AttachTransform = WeaponRow.AttachTransform;
	State.SecondaryWeaponMesh = WeaponRow.SecondaryWeaponMesh;
	State.SecondaryAttachSocketName = WeaponRow.SecondaryAttachSocketName;
	State.SecondaryAttachTransform = WeaponRow.SecondaryAttachTransform;
	State.TraceRadius = FMath::Max(0.0f, WeaponRow.TraceRadius);
	State.bValid = WeaponRow.ItemTag.IsValid();
	return State;
}

FMVWeaponHitSnapshot UMVWeaponComponent::MakeHitSnapshotFromState(const FMVEquippedWeaponState& WeaponState)
{
	FMVWeaponHitSnapshot Snapshot;
	Snapshot.ItemTag = WeaponState.ItemTag;
	Snapshot.EquippedStyle = WeaponState.EquippedStyle;
	Snapshot.AttackPower = FMath::Max(0.0f, WeaponState.AttackPower);
	Snapshot.RangeType = WeaponState.RangeType;
	Snapshot.bValid = WeaponState.bValid;
	return Snapshot;
}

bool UMVWeaponComponent::CanEquipWeaponState(const FMVEquippedWeaponState& WeaponState) const
{
	if (WeaponState.EquippedStyle == EMVEquippedStyle::BareHand)
	{
		return true;
	}

	if (WeaponState.WeaponMesh.IsNull())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Cannot equip weapon because it has no mesh. ItemTag=%s."),
			*WeaponState.ItemTag.ToString());
		return false;
	}

	UObject* LoadedWeaponMesh = WeaponState.WeaponMesh.LoadSynchronous();
	if (!LoadedWeaponMesh)
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Cannot equip weapon because mesh failed to load. ItemTag=%s Mesh=%s."),
			*WeaponState.ItemTag.ToString(),
			*WeaponState.WeaponMesh.ToString());
		return false;
	}

	if (!ValidateWeaponMesh(*LoadedWeaponMesh, WeaponState.ItemTag))
	{
		return false;
	}

	if (!WeaponState.SecondaryWeaponMesh.IsNull())
	{
		UObject* LoadedSecondaryWeaponMesh = WeaponState.SecondaryWeaponMesh.LoadSynchronous();
		if (!LoadedSecondaryWeaponMesh)
		{
			UE_LOG(
				LogTemp,
				Error,
				TEXT("Cannot equip weapon because secondary mesh failed to load. ItemTag=%s Mesh=%s."),
				*WeaponState.ItemTag.ToString(),
				*WeaponState.SecondaryWeaponMesh.ToString());
			return false;
		}

		if (!ValidateWeaponMesh(*LoadedSecondaryWeaponMesh, WeaponState.ItemTag))
		{
			return false;
		}
	}

	return true;
}

bool UMVWeaponComponent::TryInitializeDefaultWeapon()
{
	const FMVWeaponTableRow* WeaponRow = ResolveWeaponRow(
		DefaultWeaponRow,
		TEXT("UMVWeaponComponent::TryInitializeDefaultWeapon"));
	if (!WeaponRow || !WeaponRow->ItemTag.IsValid())
	{
		return false;
	}

	const FGameplayTag DefaultWeaponTag = WeaponRow->ItemTag;
	if (!Inventory || (!Inventory->TryAddWeapon(DefaultWeaponRow, false) && !IsWeaponOwned(DefaultWeaponTag)))
	{
		return false;
	}

	if (!QuickSlotWeaponTags.IsValidIndex(0))
	{
		return false;
	}

	QuickSlotWeaponTags[0] = DefaultWeaponTag;
	if (EquipQuickSlotWeapon(0))
	{
		return true;
	}

	QuickSlotWeaponTags[0] = FGameplayTag();
	return false;
}

bool UMVWeaponComponent::ValidateWeaponMesh(const UObject& WeaponMesh, const FGameplayTag& ItemTag) const
{
	if (!WeaponMesh.IsA<USkeletalMesh>() && !WeaponMesh.IsA<UStaticMesh>())
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Cannot equip weapon because mesh asset is not SkeletalMesh or StaticMesh. ItemTag=%s Mesh=%s Class=%s."),
			*ItemTag.ToString(),
			*WeaponMesh.GetName(),
			*GetNameSafe(WeaponMesh.GetClass()));
		return false;
	}

	return ValidateWeaponTraceSockets(WeaponMesh, ItemTag);
}

bool UMVWeaponComponent::ValidateWeaponTraceSockets(
	const UObject& WeaponMesh,
	const FGameplayTag& ItemTag) const
{
	TArray<FName> MissingSocketNames;
	for (const FName SocketName : MVWeaponMakeRequiredTraceSocketNames())
	{
		bool bHasSocket = false;
		if (const USkeletalMesh* SkeletalMesh = Cast<USkeletalMesh>(&WeaponMesh))
		{
			bHasSocket = SkeletalMesh->FindSocket(SocketName) != nullptr;
		}
		else if (const UStaticMesh* StaticMesh = Cast<UStaticMesh>(&WeaponMesh))
		{
			bHasSocket = StaticMesh->FindSocket(SocketName) != nullptr;
		}

		if (!bHasSocket)
		{
			MissingSocketNames.Add(SocketName);
		}
	}

	if (MissingSocketNames.IsEmpty())
	{
		return true;
	}

	TArray<FString> MissingSocketStrings;
	for (const FName SocketName : MissingSocketNames)
	{
		MissingSocketStrings.Add(SocketName.ToString());
	}

	UE_LOG(
		LogTemp,
		Error,
		TEXT("Weapon mesh is missing required trace sockets. ItemTag=%s Mesh=%s Missing=%s."),
		*ItemTag.ToString(),
		*WeaponMesh.GetName(),
		*FString::Join(MissingSocketStrings, TEXT(", ")));
	return false;
}

void UMVWeaponComponent::SyncOwnerEquippedStyle() const
{
	if (AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner()))
	{
		OwnerCharacter->SetEquippedStyle(CurrentWeaponState.EquippedStyle);
	}
}

void UMVWeaponComponent::RefreshOwnerCombatComponent() const
{
	if (AActor* Owner = GetOwner())
	{
		if (UMVCombatComponent* CombatComponent = Owner->FindComponentByClass<UMVCombatComponent>())
		{
			CombatComponent->ChangeWeapon(CurrentWeaponState.EquippedStyle);
		}
	}
}

void UMVWeaponComponent::RefreshOwnerCombatSkillSlot(const EMVSkillSlot SkillSlot) const
{
	if (AActor* Owner = GetOwner())
	{
		if (UMVCombatComponent* CombatComponent = Owner->FindComponentByClass<UMVCombatComponent>())
		{
			CombatComponent->RefreshSkillSlot(SkillSlot);
		}
	}
}

void UMVWeaponComponent::ApplyWeaponVisual()
{
	if (!bManageWeaponMesh)
	{
		return;
	}

	if (CurrentWeaponState.WeaponMesh.IsNull())
	{
		if (CurrentWeaponState.ItemTag.IsValid() && CurrentWeaponState.EquippedStyle != EMVEquippedStyle::BareHand)
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Equipped weapon has no visual mesh. ItemTag=%s."),
				*CurrentWeaponState.ItemTag.ToString());
		}
		ClearWeaponVisual();
		return;
	}

	UObject* LoadedWeaponMesh = CurrentWeaponState.WeaponMesh.LoadSynchronous();
	if (!LoadedWeaponMesh)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Failed to load weapon mesh. ItemTag=%s Mesh=%s."),
			*CurrentWeaponState.ItemTag.ToString(),
			*CurrentWeaponState.WeaponMesh.ToString());
		ClearWeaponVisual();
		return;
	}
	if (!ValidateWeaponMesh(*LoadedWeaponMesh, CurrentWeaponState.ItemTag))
	{
		ClearWeaponVisual();
		return;
	}

	ApplyWeaponMeshVisual(
		LoadedWeaponMesh,
		WeaponMeshComponent,
		CurrentWeaponState.AttachSocketName,
		CurrentWeaponState.AttachTransform,
		TEXT("EquippedWeaponMeshComponent"));

	if (CurrentWeaponState.SecondaryWeaponMesh.IsNull())
	{
		ClearWeaponMeshVisual(SecondaryWeaponMeshComponent);
		return;
	}

	UObject* LoadedSecondaryWeaponMesh = CurrentWeaponState.SecondaryWeaponMesh.LoadSynchronous();
	if (!LoadedSecondaryWeaponMesh)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Failed to load secondary weapon mesh. ItemTag=%s Mesh=%s."),
			*CurrentWeaponState.ItemTag.ToString(),
			*CurrentWeaponState.SecondaryWeaponMesh.ToString());
		ClearWeaponMeshVisual(SecondaryWeaponMeshComponent);
		return;
	}
	if (!ValidateWeaponMesh(*LoadedSecondaryWeaponMesh, CurrentWeaponState.ItemTag))
	{
		ClearWeaponMeshVisual(SecondaryWeaponMeshComponent);
		return;
	}

	ApplyWeaponMeshVisual(
		LoadedSecondaryWeaponMesh,
		SecondaryWeaponMeshComponent,
		CurrentWeaponState.SecondaryAttachSocketName,
		CurrentWeaponState.SecondaryAttachTransform,
		TEXT("SecondaryEquippedWeaponMeshComponent"));
}

void UMVWeaponComponent::ApplyWeaponMeshVisual(
	UObject* LoadedWeaponMesh,
	TObjectPtr<UMeshComponent>& MeshComponentStorage,
	const FName AttachSocketName,
	const FTransform& RelativeTransform,
	const TCHAR* ComponentNameBase)
{
	if (!LoadedWeaponMesh)
	{
		return;
	}

	UMeshComponent* MeshComponent = EnsureWeaponMeshComponent(
		MeshComponentStorage,
		*LoadedWeaponMesh,
		ComponentNameBase);
	if (!MeshComponent)
	{
		return;
	}

	if (USceneComponent* AttachParent = ResolveWeaponAttachParent())
	{
		if (const USkeletalMeshComponent* CharacterMesh = Cast<USkeletalMeshComponent>(AttachParent);
			CharacterMesh && !AttachSocketName.IsNone()
			&& !CharacterMesh->DoesSocketExist(AttachSocketName))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Weapon attach socket does not exist. ItemTag=%s Socket=%s CharacterMesh=%s."),
				*CurrentWeaponState.ItemTag.ToString(),
				*AttachSocketName.ToString(),
				*GetNameSafe(CharacterMesh));
		}

		MeshComponent->AttachToComponent(
			AttachParent,
			FAttachmentTransformRules::SnapToTargetNotIncludingScale,
			AttachSocketName);
	}

	if (USkeletalMeshComponent* SkeletalMeshComponent = Cast<USkeletalMeshComponent>(MeshComponent))
	{
		SkeletalMeshComponent->SetSkeletalMesh(CastChecked<USkeletalMesh>(LoadedWeaponMesh));
	}
	else if (UStaticMeshComponent* StaticMeshComponent = Cast<UStaticMeshComponent>(MeshComponent))
	{
		StaticMeshComponent->SetStaticMesh(CastChecked<UStaticMesh>(LoadedWeaponMesh));
	}
	MeshComponent->SetRelativeTransform(RelativeTransform);
	MeshComponent->SetVisibility(true, true);
}

void UMVWeaponComponent::ClearWeaponVisual()
{
	ClearWeaponMeshVisual(WeaponMeshComponent);
	ClearWeaponMeshVisual(SecondaryWeaponMeshComponent);
}

void UMVWeaponComponent::ClearWeaponMeshVisual(TObjectPtr<UMeshComponent>& MeshComponentStorage)
{
	if (!MeshComponentStorage)
	{
		return;
	}

	if (USkeletalMeshComponent* SkeletalMeshComponent = Cast<USkeletalMeshComponent>(MeshComponentStorage))
	{
		SkeletalMeshComponent->SetSkeletalMesh(nullptr);
	}
	else if (UStaticMeshComponent* StaticMeshComponent = Cast<UStaticMeshComponent>(MeshComponentStorage))
	{
		StaticMeshComponent->SetStaticMesh(nullptr);
	}
	MeshComponentStorage->SetVisibility(false, true);
}

UMeshComponent* UMVWeaponComponent::EnsureWeaponMeshComponent(
	TObjectPtr<UMeshComponent>& MeshComponentStorage,
	const UObject& WeaponMesh,
	const TCHAR* ComponentNameBase)
{
	const bool bNeedsSkeletalMeshComponent = WeaponMesh.IsA<USkeletalMesh>();
	const bool bHasCompatibleComponent =
		(bNeedsSkeletalMeshComponent && Cast<USkeletalMeshComponent>(MeshComponentStorage))
		|| (!bNeedsSkeletalMeshComponent && Cast<UStaticMeshComponent>(MeshComponentStorage));
	if (bHasCompatibleComponent)
	{
		return MeshComponentStorage;
	}

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return nullptr;
	}

	if (MeshComponentStorage)
	{
		MeshComponentStorage->DestroyComponent();
		MeshComponentStorage = nullptr;
	}

	const FName WeaponMeshComponentName = MakeUniqueObjectName(
		Owner,
		bNeedsSkeletalMeshComponent ? USkeletalMeshComponent::StaticClass() : UStaticMeshComponent::StaticClass(),
		ComponentNameBase);
	MeshComponentStorage = bNeedsSkeletalMeshComponent
		? Cast<UMeshComponent>(NewObject<USkeletalMeshComponent>(Owner, WeaponMeshComponentName))
		: Cast<UMeshComponent>(NewObject<UStaticMeshComponent>(Owner, WeaponMeshComponentName));
	if (!MeshComponentStorage)
	{
		return nullptr;
	}

	MeshComponentStorage->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComponentStorage->SetVisibility(false, true);
	MeshComponentStorage->RegisterComponent();
	return MeshComponentStorage;
}

USceneComponent* UMVWeaponComponent::ResolveWeaponAttachParent() const
{
	if (const AMVCharacterBase* OwnerCharacter = Cast<AMVCharacterBase>(GetOwner()))
	{
		if (USkeletalMeshComponent* CharacterMesh = OwnerCharacter->GetMesh())
		{
			return CharacterMesh;
		}
	}

	return GetOwner() ? GetOwner()->GetRootComponent() : nullptr;
}

void UMVWeaponComponent::InitSkillTreeStates()
{
	for (auto& Pair : SkillTreeStates)
	{
		// Find the SkillMap corresponding to the WeaponStyle of the SkillTreeState
		TObjectPtr<UMVWeaponSkillMap>* FoundSkillMap = SkillBlueprint.Find(Pair.Key);
		if (!FoundSkillMap || !*FoundSkillMap)
		{
			continue;
		}

		UMVWeaponSkillMap* SkillMap = FoundSkillMap->Get();
		InitSkillSlotState(Pair.Value, EMVSkillSlot::PassiveSkill, SkillMap->PassiveSkill);
		InitSkillSlotState(Pair.Value, EMVSkillSlot::QSkill, SkillMap->QSkill);
		InitSkillSlotState(Pair.Value, EMVSkillSlot::WSkill, SkillMap->WSkill);
		InitSkillSlotState(Pair.Value, EMVSkillSlot::ESkill, SkillMap->ESkill);
		InitSkillSlotState(Pair.Value, EMVSkillSlot::RSkill, SkillMap->RSkill);
	}
}

void UMVWeaponComponent::InitSkillSlotState(
	FMVSkillTreeState& SkillTreeState,
	const EMVSkillSlot SkillSlot,
	const TSet<FMVWeaponSkillMapData>& Skills) const
{
	if (MVSkillSelectionData::IsActiveSlot(SkillSlot))
	{
		const auto* Map = SkillBlueprint.Find(SkillTreeState.EquippedStyle);
		if (Map && *Map) MVSkillSelectionData::InitializeActiveSlot(**Map, SkillSlot, SkillTreeState);
		return;
	}
	bool bFoundAutoUnlockedSkill = false;

	for (const FMVWeaponSkillMapData& Skill : Skills)
	{
		const FDataTableRowHandle& RowHandle = Skill.SkillRowHandle.RowHandle;
		if (!RowHandle.DataTable || RowHandle.RowName.IsNone())
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Invalid weapon skill row ignored. Owner=%s Style=%d Slot=%d DataTable=%s Row=%s."),
				*GetNameSafe(GetOwner()),
				static_cast<int32>(SkillTreeState.EquippedStyle),
				static_cast<int32>(SkillSlot),
				*GetNameSafe(RowHandle.DataTable),
				*RowHandle.RowName.ToString());
			continue;
		}

		if (Skill.RequiredPoints > 0)
		{
			continue;
		}

		bFoundAutoUnlockedSkill = true;
		SkillTreeState.UnlockedSkills.Add(Skill.SkillRowHandle);
		if (SkillSlot != EMVSkillSlot::PassiveSkill
			&& !SkillTreeState.EquippedSkill.Contains(SkillSlot))
		{
			SkillTreeState.EquippedSkill.Add(SkillSlot, RowHandle);
		}
	}

	if (SkillSlot != EMVSkillSlot::PassiveSkill
		&& !bFoundAutoUnlockedSkill && !SkillTreeState.EquippedSkill.Contains(SkillSlot))
	{
		UE_LOG(
			LogTemp,
			Error,
			TEXT("Weapon skill slot has no valid auto-unlocked default. Owner=%s Style=%d Slot=%d."),
			*GetNameSafe(GetOwner()),
			static_cast<int32>(SkillTreeState.EquippedStyle),
			static_cast<int32>(SkillSlot));
	}
}
