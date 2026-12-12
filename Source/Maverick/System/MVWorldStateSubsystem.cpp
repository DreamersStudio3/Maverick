#include "System/MVWorldStateSubsystem.h"

#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "System/MVWorldSaveGame.h"

#if PLATFORM_WINDOWS
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
const int32 MVWorldStateCurrentSaveVersion = 6;

FString WorldStateResolveFallbackSlotName(const FString& RequestedSlotName, const FString& DefaultSlotName)
{
	if (!RequestedSlotName.IsEmpty())
	{
		return RequestedSlotName;
	}

	return DefaultSlotName.IsEmpty() ? FString(TEXT("MaverickDefault")) : DefaultSlotName;
}

bool MVWorldStateWriteSlot(UMVWorldSaveGame& SaveGame, const FString& SlotName, const int32 UserIndex)
{
#if PLATFORM_WINDOWS
	// Windows의 기본 SaveGame과 같은 경로·형식을 사용한다. 쓰기가 끝난 파일만 기존 슬롯과 교체한다.
	TArray<uint8> Bytes;
	if (!UGameplayStatics::SaveGameToMemory(&SaveGame, Bytes))
	{
		return false;
	}

	const FString Destination = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("SaveGames") / (SlotName + TEXT(".sav")));
	const FString Temporary = Destination + TEXT(".") + FGuid::NewGuid().ToString(EGuidFormats::Digits) + TEXT(".tmp");
	if (FFileHelper::SaveArrayToFile(Bytes, *Temporary)
		&& ::MoveFileExW(*Temporary, *Destination, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		return true;
	}

	IFileManager::Get().Delete(*Temporary, false, false, true);
	return false;
#else
	return UGameplayStatics::SaveGameToSlot(&SaveGame, SlotName, UserIndex);
#endif
}
}

void UMVWorldStateSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	ResetSaveData();
	ActiveSaveSlotName = ResolveSlotName(DefaultSaveSlotName);
	ActiveUserIndex = DefaultUserIndex;
	if (DoesSaveSlotExist(ActiveSaveSlotName, ActiveUserIndex)
		&& !LoadFromSlot(ActiveSaveSlotName, ActiveUserIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("WorldState: failed to load default slot %s"), *ActiveSaveSlotName);
	}
}

void UMVWorldStateSubsystem::Deinitialize()
{
	ResetSaveData();

	Super::Deinitialize();
}

UMVWorldStateSubsystem* UMVWorldStateSubsystem::Get(const UObject* WorldContextObject)
{
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UMVWorldStateSubsystem>() : nullptr;
}

FName UMVWorldStateSubsystem::GetRestPointMapId(const UWorld& World)
{
	return FName(*UWorld::RemovePIEPrefix(World.GetOutermost()->GetName()));
}

bool UMVWorldStateSubsystem::SaveToSlot(const FString& SlotName, const int32 UserIndex)
{
	const FString ResolvedSlotName = ResolveSlotName(SlotName);
	UMVWorldSaveGame* SaveGame = Cast<UMVWorldSaveGame>(UGameplayStatics::CreateSaveGameObject(UMVWorldSaveGame::StaticClass()));
	if (!SaveGame)
	{
		return false;
	}

	SaveGame->SaveData = CurrentSaveData;
	SaveGame->SaveData.SaveVersion = MVWorldStateCurrentSaveVersion;
	SaveGame->SaveData.SavedAtUtcIso8601 = FDateTime::UtcNow().ToIso8601();

	if (!MVWorldStateWriteSlot(*SaveGame, ResolvedSlotName, UserIndex))
	{
		return false;
	}

	ActiveSaveSlotName = ResolvedSlotName;
	ActiveUserIndex = UserIndex;
	CurrentSaveData.SaveVersion = SaveGame->SaveData.SaveVersion;
	CurrentSaveData.SavedAtUtcIso8601 = SaveGame->SaveData.SavedAtUtcIso8601;
	bSaveDataDirty = false;
	bActiveSaveFailed = false;
	OnWorldStateSaved.Broadcast(ActiveSaveSlotName);
	return true;
}

bool UMVWorldStateSubsystem::SaveToDefaultSlot()
{
	return SaveToSlot(DefaultSaveSlotName, DefaultUserIndex);
}

bool UMVWorldStateSubsystem::SaveActiveSlot()
{
	if (SaveToSlot(ActiveSaveSlotName, ActiveUserIndex))
	{
		return true;
	}

	bActiveSaveFailed = true;
	UE_LOG(LogTemp, Warning, TEXT("WorldState: failed to write active slot %s."), *ActiveSaveSlotName);
	return false;
}

bool UMVWorldStateSubsystem::LoadFromSlot(const FString& SlotName, const int32 UserIndex)
{
	const FString ResolvedSlotName = ResolveSlotName(SlotName);
	if (!UGameplayStatics::DoesSaveGameExist(ResolvedSlotName, UserIndex))
	{
		return false;
	}

	USaveGame* LoadedSaveGame = UGameplayStatics::LoadGameFromSlot(ResolvedSlotName, UserIndex);
	const UMVWorldSaveGame* WorldSaveGame = Cast<UMVWorldSaveGame>(LoadedSaveGame);
	if (!WorldSaveGame)
	{
		return false;
	}

	CurrentSaveData = WorldSaveGame->SaveData;
	++SaveDataGeneration;
	UpgradeSaveData();
	
	ActiveSaveSlotName = ResolvedSlotName;
	ActiveUserIndex = UserIndex;
	bSaveDataDirty = false;
	bActiveSaveFailed = false;
	OnPlayerProgressionChanged.Broadcast(CurrentSaveData.PlayerProgression);
	OnWorldStateLoaded.Broadcast(ActiveSaveSlotName);
	OnWorldStateChanged.Broadcast();
	return true;
}

bool UMVWorldStateSubsystem::LoadDefaultSlot()
{
	return LoadFromSlot(DefaultSaveSlotName, DefaultUserIndex);
}

bool UMVWorldStateSubsystem::LoadOrCreateDefaultSlot()
{
	if (DoesSaveSlotExist(DefaultSaveSlotName, DefaultUserIndex))
	{
		return LoadDefaultSlot();
	}

	ResetSaveData();
	return SaveToDefaultSlot();
}

bool UMVWorldStateSubsystem::DeleteSaveSlot(const FString& SlotName, const int32 UserIndex)
{
	const FString ResolvedSlotName = ResolveSlotName(SlotName);
	return UGameplayStatics::DeleteGameInSlot(ResolvedSlotName, UserIndex);
}

bool UMVWorldStateSubsystem::DoesSaveSlotExist(const FString& SlotName, const int32 UserIndex) const
{
	return UGameplayStatics::DoesSaveGameExist(ResolveSlotName(SlotName), UserIndex);
}

void UMVWorldStateSubsystem::ResetSaveData()
{
	CurrentSaveData = FMVWorldSaveData();
	++SaveDataGeneration;
	CurrentSaveData.SaveVersion = MVWorldStateCurrentSaveVersion;
	bSaveDataDirty = false;
	bActiveSaveFailed = false;
	OnWorldStateReset.Broadcast();
	OnPlayerProgressionChanged.Broadcast(CurrentSaveData.PlayerProgression);
	OnWorldStateChanged.Broadcast();
}

void UMVWorldStateSubsystem::ApplySaveData(const FMVWorldSaveData& InSaveData)
{
	CurrentSaveData = InSaveData;
	++SaveDataGeneration;
	UpgradeSaveData();
	OnPlayerProgressionChanged.Broadcast(CurrentSaveData.PlayerProgression);
	MarkSaveDataDirty();
}

bool UMVWorldStateSubsystem::TryReplacePlayerProgression(
	const int32 ExpectedRevision,
	const FMVPlayerProgressionSaveData& NewProgression)
{
	const FMVPlayerProgressionSaveData& CurrentProgression = CurrentSaveData.PlayerProgression;

	if (ExpectedRevision < 0
		|| ExpectedRevision == MAX_int32
		|| CurrentProgression.Revision != ExpectedRevision)
	{
		return false;
	}

	if (NewProgression.DataVersion <= 0
		|| NewProgression.DataVersion != CurrentProgression.DataVersion
		|| NewProgression.BaseLevel != CurrentProgression.BaseLevel
		|| NewProgression.Currency < 0
		|| NewProgression.Revision != ExpectedRevision + 1)
	{
		return false;
	}

	for (const TPair<FGameplayTag, int32>& Rank : NewProgression.InvestedRanks)
	{
		if (!Rank.Key.IsValid() || Rank.Value < 0)
		{
			return false;
		}
	}

	CurrentSaveData.PlayerProgression = NewProgression;

	OnPlayerProgressionChanged.Broadcast(CurrentSaveData.PlayerProgression);

	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::SetLastCheckpoint(
	const FName CheckpointId,
	const FName FieldId,
	const FTransform& Transform,
	const FName MapName)
{
	if (CheckpointId.IsNone())
	{
		return false;
	}

	CurrentSaveData.LastCheckpoint.bHasCheckpoint = true;
	CurrentSaveData.LastCheckpoint.CheckpointId = CheckpointId;
	CurrentSaveData.LastCheckpoint.FieldId = FieldId;
	CurrentSaveData.LastCheckpoint.MapName = MapName.IsNone() ? ResolveCurrentMapName() : MapName;
	CurrentSaveData.LastCheckpoint.Transform = Transform;
	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::TryGetLastCheckpoint(FMVCheckpointSaveData& OutCheckpoint) const
{
	OutCheckpoint = CurrentSaveData.LastCheckpoint;
	return CurrentSaveData.LastCheckpoint.bHasCheckpoint;
}

bool UMVWorldStateSubsystem::RecordRestPoint(
	const FName RestPointId, const FName FieldId, const FTransform& Transform)
{
	const UWorld* World = GetWorld();
	if (!World || RestPointId.IsNone() || FieldId.IsNone() || !Transform.IsValid())
	{
		return false;
	}

	const FName MapName = GetRestPointMapId(*World);
	FMVCheckpointSaveData& Last = CurrentSaveData.LastRestPoint;
	TArray<FMVRestPointDiscovery>& Discovered = CurrentSaveData.DiscoveredRestPoints;
	const bool bDiscovered = Discovered.ContainsByPredicate([=](const FMVRestPointDiscovery& Point)
	{
		return Point.MapName == MapName && Point.FieldId == FieldId && Point.RestPointId == RestPointId;
	});
	if (bDiscovered && Last.bHasCheckpoint && Last.CheckpointId == RestPointId
		&& Last.FieldId == FieldId && Last.MapName == MapName && Last.Transform.Equals(Transform))
	{
		return false;
	}

	if (!bDiscovered)
	{
		FMVRestPointDiscovery& Point = Discovered.AddDefaulted_GetRef();
		Point.MapName = MapName;
		Point.FieldId = FieldId;
		Point.RestPointId = RestPointId;
	}

	Last.bHasCheckpoint = true;
	Last.CheckpointId = RestPointId;
	Last.FieldId = FieldId;
	Last.MapName = MapName;
	Last.Transform = Transform;
	MarkSaveDataDirty();
	return true;
}

void UMVWorldStateSubsystem::SetPlayerItemProgress(FMVInventorySaveData&& Inventory, FMVWeaponProgressSaveData&& Weapons)
{
	CurrentSaveData.Inventory = MoveTemp(Inventory);
	CurrentSaveData.WeaponProgress = MoveTemp(Weapons);
	MarkSaveDataDirty();
}

bool UMVWorldStateSubsystem::TryCommitPlacedPickup(
	const FName FieldId, const FName PickupId, FMVInventorySaveData&& Inventory)
{
	if (FieldId.IsNone() || PickupId.IsNone() || !Inventory.bHasRecord || FindFieldObjectRecord(FieldId, PickupId))
	{
		return false;
	}

	FMVFieldObjectSaveData& Record = CurrentSaveData.FieldObjects.AddDefaulted_GetRef();
	Record.FieldId = FieldId;
	Record.ObjectId = PickupId;
	Record.bConsumed = true;
	Record.StateId = TEXT("Consumed");
	CurrentSaveData.Inventory = MoveTemp(Inventory);
	bSaveDataDirty = true;
	SaveActiveSlot();
	OnWorldStateChanged.Broadcast();
	return true;
}

void UMVWorldStateSubsystem::QueueEnemyReward(FMVPendingEnemyReward&& Reward)
{
	CurrentSaveData.PendingEnemyRewards.Add(MoveTemp(Reward));
	bSaveDataDirty = true;
}

void UMVWorldStateSubsystem::CommitEnemyRewardGrants(
	TArray<FMVPendingEnemyReward>&& Remaining, FMVInventorySaveData&& Inventory)
{
	CurrentSaveData.PendingEnemyRewards = MoveTemp(Remaining);
	CurrentSaveData.Inventory = MoveTemp(Inventory);
	bSaveDataDirty = true;
}

bool UMVWorldStateSubsystem::SetFieldObjectState(
	const FName FieldId,
	const FName ObjectId,
	const bool bConsumed,
	const FName StateId)
{
	if (FieldId.IsNone() || ObjectId.IsNone())
	{
		return false;
	}

	if (FMVFieldObjectSaveData* ExistingRecord = FindFieldObjectRecord(FieldId, ObjectId))
	{
		if (ExistingRecord->bConsumed == bConsumed && ExistingRecord->StateId == StateId)
		{
			return true;
		}

		ExistingRecord->bConsumed = bConsumed;
		ExistingRecord->StateId = StateId;
		MarkSaveDataDirty();
		return true;
	}

	FMVFieldObjectSaveData NewRecord;
	NewRecord.FieldId = FieldId;
	NewRecord.ObjectId = ObjectId;
	NewRecord.bConsumed = bConsumed;
	NewRecord.StateId = StateId;
	CurrentSaveData.FieldObjects.Add(NewRecord);
	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::MarkOneTimeSpawnConsumed(const FName FieldId, const FName ObjectId)
{
	return SetFieldObjectState(FieldId, ObjectId, true, FName(TEXT("Consumed")));
}

bool UMVWorldStateSubsystem::IsOneTimeSpawnConsumed(const FName FieldId, const FName ObjectId) const
{
	const FMVFieldObjectSaveData* Record = FindFieldObjectRecord(FieldId, ObjectId);
	return Record && Record->bConsumed;
}

bool UMVWorldStateSubsystem::SetWorldFlag(const FName FlagId, const bool bValue)
{
	if (FlagId.IsNone())
	{
		return false;
	}

	if (FMVWorldFlagSaveData* ExistingRecord = FindWorldFlagRecord(FlagId))
	{
		if (ExistingRecord->bValue == bValue)
		{
			return true;
		}

		ExistingRecord->bValue = bValue;
		MarkSaveDataDirty();
		return true;
	}

	FMVWorldFlagSaveData NewRecord;
	NewRecord.FlagId = FlagId;
	NewRecord.bValue = bValue;
	CurrentSaveData.WorldFlags.Add(NewRecord);
	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::GetWorldFlag(const FName FlagId, const bool bDefaultValue) const
{
	const FMVWorldFlagSaveData* Record = FindWorldFlagRecord(FlagId);
	return Record ? Record->bValue : bDefaultValue;
}

bool UMVWorldStateSubsystem::SetQuestState(const FName QuestId, const FName StateId)
{
	if (QuestId.IsNone())
	{
		return false;
	}

	FMVQuestSaveData& QuestRecord = FindOrAddQuestRecord(QuestId);
	if (QuestRecord.StateId == StateId)
	{
		return true;
	}

	QuestRecord.StateId = StateId;
	MarkSaveDataDirty();
	return true;
}

FName UMVWorldStateSubsystem::GetQuestState(const FName QuestId) const
{
	const FMVQuestSaveData* QuestRecord = FindQuestRecord(QuestId);
	return QuestRecord ? QuestRecord->StateId : NAME_None;
}

bool UMVWorldStateSubsystem::SetQuestObjectiveValue(
	const FName QuestId,
	const FName ObjectiveId,
	const int32 Value)
{
	if (QuestId.IsNone() || ObjectiveId.IsNone())
	{
		return false;
	}

	FMVQuestSaveData& QuestRecord = FindOrAddQuestRecord(QuestId);
	if (const int32* ExistingValue = QuestRecord.ObjectiveValues.Find(ObjectiveId))
	{
		if (*ExistingValue == Value)
		{
			return true;
		}
	}

	QuestRecord.ObjectiveValues.Add(ObjectiveId, Value);
	MarkSaveDataDirty();
	return true;
}

int32 UMVWorldStateSubsystem::GetQuestObjectiveValue(
	const FName QuestId,
	const FName ObjectiveId,
	const int32 DefaultValue) const
{
	const FMVQuestSaveData* QuestRecord = FindQuestRecord(QuestId);
	const int32* Value = QuestRecord ? QuestRecord->ObjectiveValues.Find(ObjectiveId) : nullptr;
	return Value ? *Value : DefaultValue;
}

bool UMVWorldStateSubsystem::CompleteQuest(const FName QuestId)
{
	if (QuestId.IsNone())
	{
		return false;
	}

	FMVQuestSaveData& QuestRecord = FindOrAddQuestRecord(QuestId);
	if (QuestRecord.bCompleted)
	{
		return true;
	}

	QuestRecord.bCompleted = true;
	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::IsQuestCompleted(const FName QuestId) const
{
	const FMVQuestSaveData* QuestRecord = FindQuestRecord(QuestId);
	return QuestRecord && QuestRecord->bCompleted;
}

bool UMVWorldStateSubsystem::RecordBossIntroCompleted(const FName IntroId, const FTransform& BossTransform)
{
	if (IntroId.IsNone() || BossTransform.ContainsNaN() || !BossTransform.IsValid()) return false;
	FMVBossIntroSaveData Existing;
	if (TryGetBossIntroCompleted(IntroId, Existing)) return true;
	FMVBossIntroSaveData Record;
	Record.IntroId = IntroId;
	Record.MapName = ResolveCurrentMapName();
	Record.BossTransform = BossTransform;
	CurrentSaveData.BossIntros.Add(Record);
	MarkSaveDataDirty();
	return true;
}

bool UMVWorldStateSubsystem::TryGetBossIntroCompleted(const FName IntroId, FMVBossIntroSaveData& OutRecord) const
{
	OutRecord = FMVBossIntroSaveData();
	if (IntroId.IsNone()) return false;
	const FName MapName = ResolveCurrentMapName();
	const FMVBossIntroSaveData* Record = CurrentSaveData.BossIntros.FindByPredicate(
		[IntroId, MapName](const FMVBossIntroSaveData& Item) { return Item.IntroId == IntroId && Item.MapName == MapName; });
	if (!Record) return false;
	OutRecord = *Record;
	return true;
}

bool UMVWorldStateSubsystem::MarkBossIntroWatched(const FName IntroKey)
{
	if (IntroKey.IsNone()) return false;
	const FName FlagId(*FString::Printf(TEXT("BossIntroWatched.%s"), *IntroKey.ToString()));
	if (GetWorldFlag(FlagId, false)) return true;
	SetWorldFlag(FlagId, true);
	return SaveActiveSlot();
}

bool UMVWorldStateSubsystem::HasWatchedBossIntro(const FName IntroKey) const
{
	return !IntroKey.IsNone()
		&& GetWorldFlag(FName(*FString::Printf(TEXT("BossIntroWatched.%s"), *IntroKey.ToString())), false);
}

void UMVWorldStateSubsystem::UpgradeSaveData()
{
	if (CurrentSaveData.SaveVersion < 4)
	{
		CurrentSaveData.DiscoveredRestPoints.Reset();
		CurrentSaveData.LastRestPoint = FMVCheckpointSaveData();
		CurrentSaveData.WeaponProgress = FMVWeaponProgressSaveData();
	}
	if (CurrentSaveData.SaveVersion < 6)
	{
		// 스킬 진행 키가 무기 스타일 열거형에서 Weapon.Type 태그로 바뀌어 이전 스킬 기록은 버린다
		CurrentSaveData.WeaponProgress.SkillsByWeaponType.Reset();
	}
	if (CurrentSaveData.SaveVersion < 2)
	{
		CurrentSaveData.PlayerProgression = FMVPlayerProgressionSaveData();
	}

	CurrentSaveData.PlayerProgression.DataVersion =
		FMath::Max(1, CurrentSaveData.PlayerProgression.DataVersion);

	CurrentSaveData.PlayerProgression.BaseLevel =
		FMath::Max(1, CurrentSaveData.PlayerProgression.BaseLevel);

	CurrentSaveData.PlayerProgression.Currency =
		FMath::Max<int64>(0, CurrentSaveData.PlayerProgression.Currency);

	CurrentSaveData.PlayerProgression.Revision =
		FMath::Max(0, CurrentSaveData.PlayerProgression.Revision);

	CurrentSaveData.SaveVersion = MVWorldStateCurrentSaveVersion;
}

void UMVWorldStateSubsystem::MarkSaveDataDirty()
{
	bSaveDataDirty = true;
	OnWorldStateChanged.Broadcast();
}

FString UMVWorldStateSubsystem::ResolveSlotName(const FString& SlotName) const
{
	return WorldStateResolveFallbackSlotName(SlotName, DefaultSaveSlotName);
}

FName UMVWorldStateSubsystem::ResolveCurrentMapName() const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return NAME_None;
	}

	return FName(*UGameplayStatics::GetCurrentLevelName(World, true));
}

FMVFieldObjectSaveData* UMVWorldStateSubsystem::FindFieldObjectRecord(const FName FieldId, const FName ObjectId)
{
	return CurrentSaveData.FieldObjects.FindByPredicate([FieldId, ObjectId](const FMVFieldObjectSaveData& Record)
	{
		return Record.FieldId == FieldId && Record.ObjectId == ObjectId;
	});
}

const FMVFieldObjectSaveData* UMVWorldStateSubsystem::FindFieldObjectRecord(
	const FName FieldId,
	const FName ObjectId) const
{
	return CurrentSaveData.FieldObjects.FindByPredicate([FieldId, ObjectId](const FMVFieldObjectSaveData& Record)
	{
		return Record.FieldId == FieldId && Record.ObjectId == ObjectId;
	});
}

FMVWorldFlagSaveData* UMVWorldStateSubsystem::FindWorldFlagRecord(const FName FlagId)
{
	return CurrentSaveData.WorldFlags.FindByPredicate([FlagId](const FMVWorldFlagSaveData& Record)
	{
		return Record.FlagId == FlagId;
	});
}

const FMVWorldFlagSaveData* UMVWorldStateSubsystem::FindWorldFlagRecord(const FName FlagId) const
{
	return CurrentSaveData.WorldFlags.FindByPredicate([FlagId](const FMVWorldFlagSaveData& Record)
	{
		return Record.FlagId == FlagId;
	});
}

FMVQuestSaveData* UMVWorldStateSubsystem::FindQuestRecord(const FName QuestId)
{
	return CurrentSaveData.Quests.FindByPredicate([QuestId](const FMVQuestSaveData& Record)
	{
		return Record.QuestId == QuestId;
	});
}

const FMVQuestSaveData* UMVWorldStateSubsystem::FindQuestRecord(const FName QuestId) const
{
	return CurrentSaveData.Quests.FindByPredicate([QuestId](const FMVQuestSaveData& Record)
	{
		return Record.QuestId == QuestId;
	});
}

FMVQuestSaveData& UMVWorldStateSubsystem::FindOrAddQuestRecord(const FName QuestId)
{
	if (FMVQuestSaveData* ExistingRecord = FindQuestRecord(QuestId))
	{
		return *ExistingRecord;
	}

	FMVQuestSaveData NewRecord;
	NewRecord.QuestId = QuestId;
	return CurrentSaveData.Quests.Add_GetRef(NewRecord);
}
