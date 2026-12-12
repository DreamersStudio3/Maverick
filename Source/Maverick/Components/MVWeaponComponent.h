#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "Struct/MVWeaponTypes.h"
#include "Struct/MVSkillTree.h" 
#include "Tables/MVWeaponTableTypes.h"
#include "Interface/MVActionInputHandlerInterface.h"
#include "DataAsset/MVWeaponSkillMap.h"
#include "Enum/MVCombatActionTypes.h"
#include "Enum/MVEquipmentEnums.h"
#include "Weapon/Skill/MVSkillSelectionTypes.h"

#include "MVWeaponComponent.generated.h"

class UMeshComponent;
class UObject;
class USceneComponent;
class UMVInventoryComponent;
class UMVRestPointSubsystem;
class UMVWorldStateSubsystem;
class UMVLocomotionStanceData;
class UMVWeaponStanceData;
struct FMVInventorySaveData;
struct FMVWeaponProgressSaveData;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMVOnEquippedWeaponChanged, const FMVEquippedWeaponState&, WeaponState);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMVOnOwnedWeaponsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMVOnQuickSlotsChanged);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMVOnPassiveOptionsChanged);
DECLARE_MULTICAST_DELEGATE_OneParam(FMVOnSkillSelectionChanged, const FMVSkillSelectionContext&);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMVOnActiveStanceChanged, FGameplayTag, StanceTag, UMVWeaponStanceData*, Stance);

/** 무기 종류로 걸러진 패시브 후보의 스킬 행과 현재 해금 상태. */
USTRUCT(BlueprintType)
struct FMVPassiveSkillCandidate
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Skill|Passive")
	FDataTableRowHandle SkillRowHandle;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Skill|Passive")
	int32 RequiredPoints = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Skill|Passive")
	bool bUnlocked = false;
};

/**
 * 인벤토리의 소유 태그를 참조해 퀵슬롯, 장착, 무기 스킬 진행을 관리한다.
 * BeginPlay에서 소지품을 먼저 읽고 슬롯, 장착, 무기 종류(Weapon.Type)별 QWER와 패시브를 복원한다.
 * 필드에서는 기존 슬롯을 순환한다. 편성은 유효한 거점 상세 창을 확인한 서브시스템에서 요청한다.
 * 무기 회수 시 슬롯을 비우고 장착 중이면 맨손으로 전환한다. 장착·가방 기록을 함께 저장한다.
 * 장착 시 무기 행의 Weapon.Stance.Default 스탠스를 현재 스탠스로 정하고 행의 애님 레이어를 메시에 연결한다.
 * 이후 SetActiveStance로 같은 무기의 다른 역할 스탠스로 바꾸면 OnActiveStanceChanged로 레이어·회피에 알리고,
 * 평타 세트가 현재 스탠스에 있으므로 CombatComponent 평타 맵을 다시 만든다.
 */
UCLASS(ClassGroup = (Maverick), meta = (BlueprintSpawnableComponent))
class MAVERICK_API UMVWeaponComponent : public UActorComponent, public IMVActionInputHandlerInterface
{
	GENERATED_BODY()

public:
	UMVWeaponComponent();

protected:
	virtual void BeginPlay() override;
	
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:
	UFUNCTION(BlueprintCallable, Category = "Maverick|Weapon|Quick Slot")
	bool CycleWeapon();

	UFUNCTION(BlueprintCallable, Category = "Maverick|Weapon|Ownership")
	bool AcquireWeapon(const FDataTableRowHandle& WeaponRowHandle);

	UFUNCTION(BlueprintCallable, Category = "Maverick|Weapon|Ownership")
	bool DiscardWeapon(FGameplayTag WeaponTag);

	virtual bool TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput) override;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Ownership")
	TMap<FGameplayTag, FDataTableRowHandle> GetOwnedWeapons() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Ownership")
	bool IsWeaponOwned(FGameplayTag WeaponTag) const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Quick Slot")
	TArray<FGameplayTag> GetQuickSlotWeapons() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Quick Slot")
	int32 GetActiveQuickSlotIndex() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon")
	FMVEquippedWeaponState GetEquippedWeaponState() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon")
	FMVWeaponHitSnapshot CaptureWeaponHitSnapshot() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon")
	float GetEquippedWeaponAttackPower() const;

	/** 장착 무기의 Weapon.Type 태그. 스킬맵·스킬 진행·평타 조회의 키 */
	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon")
	FGameplayTag GetEquippedWeaponType() const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon")
	EMVWeaponRangeType GetWeaponRangeType() const;

	// Skill Tree Management Functions
	UFUNCTION(BlueprintPure, Category = "Maverick|Skill")
	bool GetWeaponSkillState(FGameplayTag WeaponType, FMVSkillTreeState& Output) const;
	
	UFUNCTION(BlueprintPure, Category = "Maverick|Skill")
	bool GetSkillTree(FGameplayTag WeaponType, UMVWeaponSkillMap*& Output) const;

	/** 현재 스탠스의 평타 시작 Row. 스탠스가 없거나 행이 비면 false */
	UFUNCTION(BlueprintPure, Category = "Maverick|Combat")
	bool GetBasicAttackRow(EMVCombatActionTypes ActionType, FDataTableRowHandle& Output) const;
	
	UFUNCTION(BlueprintPure, Category = "Maverick|Skill")
	const TMap<EMVSkillSlot, FDataTableRowHandle> GetEquippedSkill(FGameplayTag WeaponType = FGameplayTag()) const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill")
	bool GetEquippedSkillRow(
		FGameplayTag WeaponType,
		EMVSkillSlot SkillSlot,
		FDataTableRowHandle& Output) const;
	
	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill")
	bool UnlockSkill(FGameplayTag WeaponType, FDataTableRowHandle RowHandle);

	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill")
	bool EquipSkill(FGameplayTag WeaponType, FDataTableRowHandle RowHandle);

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill|Passive")
	TArray<FMVPassiveSkillCandidate> GetPassiveCandidates(FGameplayTag WeaponTypeTag) const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill|Passive")
	bool GetSelectedPassive(FGameplayTag WeaponTypeTag, FDataTableRowHandle& Output) const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill|Passive")
	bool GetEquippedWeaponPassiveRow(FDataTableRowHandle& Output) const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill|Passive")
	bool SelectPassive(FGameplayTag WeaponTypeTag, FDataTableRowHandle RowHandle);

	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill|Passive")
	bool ClearSelectedPassive(FGameplayTag WeaponTypeTag);

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill|Selection")
	TArray<FMVSkillSelectionCandidate> GetSkillCandidates(const FMVSkillSelectionContext& Context) const;

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill|Selection")
	bool GetSelectedSkill(const FMVSkillSelectionContext& Context, FDataTableRowHandle& Output) const;

	/** 빈 행 요청은 패시브 선택 해제에만 사용한다. */
	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill|Selection")
	FMVSkillSelectionResult TrySelectSkill(const FMVSkillSelectionContext& Context, FDataTableRowHandle Row);

	/** 현재 선택을 재적용하지 않고 저장 자료와 디스크만 갱신한다. */
	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill|Selection")
	EMVSkillSelectionSaveStatus RetrySkillSelectionSave();

	/** 무기 종류별 패시브·QWER 실제 변경에만 발행, 같은 행 재요청은 제외. */
	FMVOnSkillSelectionChanged OnSkillSelectionChanged;

	UFUNCTION(BlueprintPure, Category = "Maverick|Skill")
	int32 GetSkillPoints() const;

	UFUNCTION(BlueprintCallable, Category = "Maverick|Skill")
	bool AddSkillPoints(int32 Points);

public:
	UPROPERTY(BlueprintAssignable, Category = "Maverick|Weapon|Event")
	FMVOnEquippedWeaponChanged OnEquippedWeaponChanged;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Weapon|Event")
	FMVOnOwnedWeaponsChanged OnOwnedWeaponsChanged;

	UPROPERTY(BlueprintAssignable, Category = "Maverick|Weapon|Event")
	FMVOnQuickSlotsChanged OnQuickSlotsChanged;

	/** 패시브 선택 요청 완료 또는 해금 성공 시 현재 후보와 선택을 다시 읽도록 알린다. */
	UPROPERTY(BlueprintAssignable, Category = "Maverick|Skill|Passive")
	FMVOnPassiveOptionsChanged OnPassiveOptionsChanged;

	/** 장착 또는 SetActiveStance로 현재 스탠스가 정해질 때마다 발행. 스탠스가 없으면 nullptr */
	UPROPERTY(BlueprintAssignable, Category = "Maverick|Weapon|Stance")
	FMVOnActiveStanceChanged OnActiveStanceChanged;

	/** 현재 무기의 역할 스탠스로 전환한다. 무기에 해당 역할이 없으면 false, 현재와 같으면 true만 반환 */
	UFUNCTION(BlueprintCallable, Category = "Maverick|Weapon|Stance", meta = (GameplayTagFilter = "Weapon.Stance"))
	bool SetActiveStance(FGameplayTag StanceTag);

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Stance")
	FGameplayTag GetActiveStanceTag() const { return ActiveStanceTag; }

	UFUNCTION(BlueprintPure, Category = "Maverick|Weapon|Stance")
	UMVWeaponStanceData* GetActiveStance() const { return ActiveStance; }

	/** 현재 스탠스의 애니메이션 스탠스. 회피 슬롯 선택에 사용 */
	const UMVLocomotionStanceData* GetActiveLocomotionStance() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Weapon|Default")
	FMVWeaponTableRow BareHandWeapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Weapon|Default")
	FDataTableRowHandle DefaultWeaponRow;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Maverick|Weapon|Quick Slot", meta = (ClampMin = "0", UIMin = "0"))
	int32 MaxQuickSlotCount = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Maverick|Weapon|Visual")
	bool bManageWeaponMesh = true;

	// 무기 종류별 평타·스킬 후보 정의. 각 맵의 WeaponType이 키
	UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Maverick|Combat")
	TArray<TObjectPtr<UMVWeaponSkillMap>> WeaponSkillMaps;

private:
	friend class UMVInventoryComponent;
	friend class UMVRestPointSubsystem;
	friend class FMVWeaponSkillSelectionRequestsTest;
	friend class FMVSkillSafeReplacementTest;
	friend class FMVSkillSelectionPersistenceTest;
	friend class FMVItemAcquisitionTest;
	EMVSkillSelectionStatus TryEquipActiveSkill(FGameplayTag WeaponType, EMVSkillSlot Slot, const FDataTableRowHandle& Row, EMVSkillSelectionSaveStatus* OutSaveStatus = nullptr);
	EMVSkillSelectionStatus ValidateSkillSelectionContext(const FMVSkillSelectionContext& Context) const;
	void BroadcastSkillSelectionChanged(FGameplayTag WeaponType, EMVSkillSlot Slot);
	FDataTableRowHandle FindOwnedWeaponRow(FGameplayTag WeaponTag) const;
	bool CanRemoveOwnedWeapon() const;
	void HandleInventoryItemChanged(FGameplayTag ItemTag, bool bWeapon);
	bool ChangeRestPointQuickSlot(int32 SlotIndex, FGameplayTag ExpectedWeapon, FGameplayTag WeaponTag, bool& bSaved);
	bool EquipQuickSlotWeapon(int32 SlotIndex);
	bool TryEquipWeaponTag(const FGameplayTag& WeaponTag, int32 QuickSlotIndex, bool bRefreshCombat = false);
	bool TryEquipWeaponRow(const FMVWeaponTableRow& WeaponRow, int32 QuickSlotIndex, bool bRefreshCombat);
	const FMVWeaponTableRow* ResolveWeaponRow(const FDataTableRowHandle& RowHandle, const TCHAR* Context) const;
	int32 FindQuickSlotIndexForItemTag(const FGameplayTag& ItemTag) const;
	void EnsureQuickSlotStorage();
	void EquipBareHand(bool bRefreshCombat = false, bool bBroadcast = true);
	void ApplyEquippedWeaponState(const FMVEquippedWeaponState& NewState, bool bRefreshCombat, bool bBroadcast = true);
	static FMVEquippedWeaponState MakeStateFromWeaponRow(const FMVWeaponTableRow& WeaponRow);
	static FMVWeaponHitSnapshot MakeHitSnapshotFromState(const FMVEquippedWeaponState& WeaponState);
	bool CanEquipWeaponState(const FMVEquippedWeaponState& WeaponState) const;
	bool TryInitializeDefaultWeapon();
	bool ValidateWeaponMesh(const UObject& WeaponMesh, const FGameplayTag& ItemTag) const;
	bool ValidateWeaponTraceSockets(const UObject& WeaponMesh, const FGameplayTag& ItemTag) const;
	void RefreshOwnerCombatComponent() const;
	void RefreshOwnerCombatSkillSlot(EMVSkillSlot SkillSlot) const;
	void RefreshOwnerCombatBasicAttacks() const;
	void ApplyWeaponVisual();
	void ResetActiveStance();
	UMVWeaponStanceData* LoadWeaponStance(FGameplayTag StanceTag) const;
	void LinkWeaponAnimLayer() const;
	void ClearWeaponVisual();
	void ApplyWeaponMeshVisual(
		UObject* LoadedWeaponMesh,
		TObjectPtr<UMeshComponent>& MeshComponentStorage,
		FName AttachSocketName,
		const FTransform& RelativeTransform,
		const TCHAR* ComponentNameBase);
	void ClearWeaponMeshVisual(TObjectPtr<UMeshComponent>& MeshComponentStorage);
	UMeshComponent* EnsureWeaponMeshComponent(
		TObjectPtr<UMeshComponent>& MeshComponentStorage,
		const UObject& WeaponMesh,
		const TCHAR* ComponentNameBase);
	USceneComponent* ResolveWeaponAttachParent() const;

	// When the SaveGame doesn't exist for SkillTreeStates, this function initializes the SkillTreeStates with default values based on the WeaponSkillMaps.
	void InitSkillTreeStates();
	void InitSkillSlotState(
		FMVSkillTreeState& SkillTreeState,
		EMVSkillSlot SkillSlot,
		const TSet<FMVWeaponSkillMapData>& Skills) const;
	/** 현재 장착·맨손·소유 무기 중 해당 종류가 있는지 */
	bool IsOwnedWeaponType(FGameplayTag WeaponTypeTag) const;
	bool IsValidPassiveCandidateRow(const FDataTableRowHandle& RowHandle) const;

	void InitializeWeaponProgress();
	void RestoreWeaponProgress(const FMVWeaponProgressSaveData& Progress, const FMVInventorySaveData& InventoryProgress);
	void NotifyWeaponProgressRestored();
	EMVSkillSelectionSaveStatus StoreWeaponProgress(bool bSaveImmediately = false) const;

	UFUNCTION()
	void HandleWeaponSaveLoaded(FString SlotName);
	
	// Todo: Apply Skill to CombatComponent. This function will be responsible for applying the equipped skills to the character's combat component, allowing the character to use the skills in combat.
	//void ApplySkillToCombatComponent();

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Weapon", meta = (AllowPrivateAccess = "true"))
	FMVEquippedWeaponState CurrentWeaponState;

	UPROPERTY(Transient)
	TObjectPtr<UMVInventoryComponent> Inventory;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Weapon|Quick Slot", meta = (AllowPrivateAccess = "true"))
	TArray<FGameplayTag> QuickSlotWeaponTags;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Weapon|Quick Slot", meta = (AllowPrivateAccess = "true"))
	int32 ActiveQuickSlotIndex = INDEX_NONE;

	UPROPERTY(Transient, VisibleAnywhere, Category = "Maverick|Weapon|Stance")
	FGameplayTag ActiveStanceTag;

	UPROPERTY(Transient, VisibleAnywhere, Category = "Maverick|Weapon|Stance")
	TObjectPtr<UMVWeaponStanceData> ActiveStance;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Weapon|Visual", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMeshComponent> WeaponMeshComponent;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Weapon|Visual", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UMeshComponent> SecondaryWeaponMeshComponent;

	// 무기 종류 → 평타·스킬 정의
	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Skill", meta = (AllowPrivateAccess = "true"))
	TMap<FGameplayTag, TObjectPtr<UMVWeaponSkillMap>> SkillBlueprint;

	// 무기 종류 → 해금·장착 스킬 진행
	UPROPERTY(BlueprintReadOnly, Category = "Maverick|Skill", meta = (AllowPrivateAccess = "true"))
	TMap<FGameplayTag, FMVSkillTreeState> SkillTreeStates;

	// Current selection by weapon kind.
	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Skill|Passive", meta = (AllowPrivateAccess = "true"))
	TMap<FGameplayTag, FDataTableRowHandle> SelectedPassiveByWeaponType;

	UPROPERTY(Transient, VisibleAnywhere, BlueprintReadOnly, Category = "Maverick|Skill", meta = (AllowPrivateAccess = "true"))
	int32 CurrentSkillPoints = 0;

	TWeakObjectPtr<UMVWorldStateSubsystem> WeaponSaveState;
	bool bRestoringWeaponProgress = false;
	bool bDeferSkillSelectionSave = false;
};
