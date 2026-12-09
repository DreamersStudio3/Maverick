// Fill out your copyright notice in the Description page of Project Settings.


#include "MVPlayerCharacter.h"
#include "Character/PC/Camera/MVPlayerSprintCamera.h"
#include "Character/PC/Input/MVPlayerGamepadSkillInput.h"
#include "DataAsset/MVLocomotionStanceData.h"
#include "Character/PC/Consumable/MVPlayerConsumable.h"
#include "Character/PC/Dodge/MVPlayerDodge.h"
#include "Character/PC/InteractionDetector/MVPlayerInteractionDetector.h"
#include "Components/MVActionComponent.h"
#include "Components/MVCombatComponent.h"
#include "Components/MVCombatSpacingComponent.h"
#include "Components/MVStatComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "LockOnTargetComponent.h"
#include "LockOnTargetExtensions/PawnRotationExtension.h"
#include "Tables/MVTableManager.h"
#include "Tags/MVGameplayTags.h"
#include "Progression/MVPlayerProgression.h"
#include "UI/System/MVUISettings.h"
#include "UI/System/MVUISubsystem.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "EngineUtils.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"

namespace
{
constexpr float MVPlayerHPRecoveryRatioPerSecond = 0.02f;
constexpr float MVPlayerSprintPivotEnterDot = -0.5f;
constexpr float MVPlayerSprintPivotExitDot = 0.5f;
constexpr float MVPlayerSprintPivotExitSpeedRatio = 0.9f;

FString MVPlayerCharacterIndexCodeToTableToken(const FGameplayTag CharacterIndexCode)
{
	if (!CharacterIndexCode.IsValid())
	{
		return FString();
	}

	const FString TagString = CharacterIndexCode.ToString();
	FString TagPrefix;
	FString TagLeaf;
	return TagString.Split(TEXT("."), &TagPrefix, &TagLeaf, ESearchCase::CaseSensitive, ESearchDir::FromEnd)
		? TagLeaf
		: TagString;
}
}


// Sets default values
AMVPlayerCharacter::AMVPlayerCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

	Dodge = CreateDefaultSubobject<UMVPlayerDodge>(TEXT("Dodge"));
	InteractionDetector = CreateDefaultSubobject<UMVPlayerInteractionDetector>(TEXT("InteractionDetector"));
	PlayerConsumable = CreateDefaultSubobject<UMVPlayerConsumable>(TEXT("PlayerConsumable"));
	PlayerProgression = CreateDefaultSubobject<UMVPlayerProgression>(TEXT("PlayerProgression"));
	SprintCamera = CreateDefaultSubobject<UMVPlayerSprintCamera>(TEXT("SprintCamera"));
	GamepadSkillInput = CreateDefaultSubobject<UMVPlayerGamepadSkillInput>(TEXT("GamepadSkillInput"));
	CharacterIndexCode = MVGameplayTags::Character_Player_P1;
	// 임시: 플레이어 행동 제약은 마나만 사용. 스태미나 제약을 되살리려면 false
	if (StatComponent)
	{
		StatComponent->bUnlimitedStamina = true;
	}
	if (CombatComponent)
	{
		CombatComponent->bUseRSkillGauge = true;
		CombatComponent->RSkillGaugeMax = 100.0f;
		CombatComponent->RSkillGaugeGainPerHit = 10.0f;
	}
	bIsSprintBlockedByStamina = false;
}

void AMVPlayerCharacter::PossessedBy(AController* NewController)
{
	auto* PlayerController = Cast<APlayerController>(NewController);
	UGameInstance* Instance = GetGameInstance();
	if (UMVUISubsystem* UI = PlayerController && Instance ? Instance->GetSubsystem<UMVUISubsystem>() : nullptr)
	{
		UI->BindItemAcquisitionPlayer(*this, *PlayerController);
	}
	Super::PossessedBy(NewController);
}

// Called when the game starts or when spawned
void AMVPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (PlayerProgression)
	{
		PlayerProgression->Initialize(*this);
	}
	
	CacheSprintActionData();

	if (Dodge)
	{
		Dodge->Initialize(*this);
	}

	if (UCharacterMovementComponent* Movement = GetCharacterMovement())
	{
		// 적 결계에 비스듬히 부딪힌 루트 모션(대각 회피 등)이 감속되지 않고 결계 둘레를 따라 돌게 한다
		Movement->ProcessRootMotionPostConvertToWorld.BindWeakLambda(this, [this](const FTransform& RootMotion, UCharacterMovementComponent*, float)
		{
			return UMVCombatSpacingComponent::RedirectRootMotionAroundBarriers(*this, RootMotion);
		});
	}

	if (InteractionDetector)
	{
		InteractionDetector->Initialize(*this);
	}

	if (PlayerConsumable)
	{
		PlayerConsumable->Initialize(this);
	}

	if (SprintCamera)
	{
		SprintCamera->Initialize(*this);
	}
}

void AMVPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SprintCamera)
	{
		SprintCamera->Deinitialize();
	}

	if (PlayerConsumable)
	{
		PlayerConsumable->Deinitialize();
	}

	if (InteractionDetector)
	{
		InteractionDetector->Deinitialize();
	}

	if (Dodge)
	{
		Dodge->Deinitialize();
	}
	
	if (PlayerProgression)
	{
		PlayerProgression->Deinitialize();
	}

	Super::EndPlay(EndPlayReason);
}

void AMVPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (InteractionDetector && PlayerInputComponent)
	{
		InteractionDetector->BindSelectionInput(*PlayerInputComponent);
	}

	if (GamepadSkillInput && PlayerInputComponent)
	{
		GamepadSkillInput->BindInput(*this, *PlayerInputComponent);
	}

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	const UInputAction* InventoryMenuAction = GetDefault<UMVUISettings>()->InventoryMenuAction;
	if (Input && InventoryMenuAction)
	{
		Input->BindAction(InventoryMenuAction, ETriggerEvent::Started, this, &ThisClass::OpenInventoryMenu);
	}
}

void AMVPlayerCharacter::OpenInventoryMenu()
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetController());
	const ULocalPlayer* LocalPlayer = PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
	const auto* Input = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	const UInputAction* Action = GetDefault<UMVUISettings>()->InventoryMenuAction;
	const UEnhancedPlayerInput* PlayerInput = Input ? Input->GetPlayerInput() : nullptr;
	if (!Action || !PlayerInput)
	{
		return;
	}

	// 메뉴가 키를 소비한 뒤에는 엔진이 첫 반복을 새 누름으로 보정할 수 있다.
	const TArray<FKey> Keys = Input->QueryKeysMappedToAction(Action);
	if (!Keys.ContainsByPredicate([PlayerInput](const FKey& Key)
	{
		const FKeyState* State = PlayerInput->GetKeyState(Key);
		return State && !State->EventCounts[IE_Pressed].IsEmpty() && State->EventCounts[IE_Repeat].IsEmpty();
	}))
	{
		return;
	}

	UGameInstance* Instance = GetGameInstance();
	if (UMVUISubsystem* UI = Instance ? Instance->GetSubsystem<UMVUISubsystem>() : nullptr)
	{
		UI->ShowInventoryWindow();
	}
}

void AMVPlayerCharacter::UpdateRecoverableStats(const float DeltaTime)
{
	if (!StatComponent || DeltaTime <= 0.0f)
	{
		return;
	}

	if (StatComponent->IsDead())
	{
		return;
	}

	UpdateSprintPivotState();

	const float SprintStaminaCostPerSecond = ResolveSprintStaminaCostPerSecond();
	if (SprintStaminaCostPerSecond <= 0.0f)
	{
		bIsSprintBlockedByStamina = false;
	}

	const bool bShouldConsumeStamina = SprintStaminaCostPerSecond > 0.0f
		&& IsCharacterMovementActive()
		&& Gait == EGait::Sprinting
		&& bHasMovementInput
		&& !ShouldPauseSprintStaminaDrain();
	if (bShouldConsumeStamina)
	{
		StatComponent->ConsumeStamina(CalculateSprintStaminaDrain(DeltaTime));

		if (StatComponent->CurrentStamina <= KINDA_SMALL_NUMBER)
		{
			StatComponent->SetCurrentStamina(0.0f);
			bIsSprintBlockedByStamina = true;
		}
	}

	Super::UpdateRecoverableStats(DeltaTime);

	if (bEnableHPAutoRegen
	&& StatComponent->CurrentHP < StatComponent->MaxHP)
	{
		StatComponent->RecoverHP(
			StatComponent->MaxHP
			* MVPlayerHPRecoveryRatioPerSecond
			* DeltaTime);
	}

	const float ResumeThreshold = StatComponent->MaxStamina * ResolveSprintResumeStaminaRatio();
	if (bIsSprintBlockedByStamina && StatComponent->CurrentStamina >= ResumeThreshold)
	{
		bIsSprintBlockedByStamina = false;
	}
}

bool AMVPlayerCharacter::CanUseSprint() const
{
	if (ActionComponent && ActionComponent->IsActionRunning())
	{
		return false;
	}

	if (PlayerConsumable && PlayerConsumable->IsHealingPotionUseActionRunning())
	{
		return false;
	}

	if (!StatComponent)
	{
		return true;
	}

	if (StatComponent->IsStaminaExhausted())
	{
		return false;
	}

	if (bIsSprintBlockedByStamina)
	{
		return false;
	}

	const float SprintStaminaCostPerSecond = ResolveSprintStaminaCostPerSecond();
	return StatComponent->CurrentStamina >= ResolveSprintMinRequiredStamina()
		&& (SprintStaminaCostPerSecond <= 0.0f || StatComponent->CurrentStamina > KINDA_SMALL_NUMBER);
}

bool AMVPlayerCharacter::ShouldForceWalkGait() const
{
	return PlayerConsumable && PlayerConsumable->IsHealingPotionUseActionRunning();
}

void AMVPlayerCharacter::CacheSprintActionData()
{
	bHasSprintActionData = false;
	SprintActionStaminaCost = 20.0f;
	SprintActionStaminaCostType = EMVActionResourceCostType::PerSecond;
	SprintActionMinRequiredStamina = 0.0f;
	SprintActionRestartStaminaPercent = FMath::Clamp(SprintResumeStaminaRatio * 100.0f, 0.0f, 100.0f);

	const FMVSprintActionRow* SprintActionDataRow = FindSprintActionRow();
	if (!SprintActionDataRow || !SprintActionDataRow->bEnabled)
	{
		return;
	}

	SprintActionStaminaCost = FMath::Max(0.0f, SprintActionDataRow->StaminaCost);
	SprintActionStaminaCostType = SprintActionDataRow->StaminaCostType;
	SprintActionMinRequiredStamina = FMath::Max(0.0f, SprintActionDataRow->MinRequiredStamina);
	SprintActionRestartStaminaPercent = SprintActionDataRow->SprintRestartStaminaPercent > 0.0f
		? FMath::Clamp(SprintActionDataRow->SprintRestartStaminaPercent, 0.0f, 100.0f)
		: FMath::Clamp(SprintResumeStaminaRatio * 100.0f, 0.0f, 100.0f);
	bHasSprintActionData = true;
}

float AMVPlayerCharacter::CalculateSprintStaminaDrain(const float DeltaTime) const
{
	if (!StatComponent || DeltaTime <= 0.0f)
	{
		return 0.0f;
	}

	switch (SprintActionStaminaCostType)
	{
	case EMVActionResourceCostType::PerSecond:
		return StatComponent->MaxStamina * SprintActionStaminaCost / 100.0f * DeltaTime;
	case EMVActionResourceCostType::None:
	case EMVActionResourceCostType::Instant:
	case EMVActionResourceCostType::OnDemand:
	default:
		return 0.0f;
	}
}

float AMVPlayerCharacter::ResolveSprintStaminaCostPerSecond() const
{
	if (!StatComponent)
	{
		return SprintActionStaminaCost;
	}

	switch (SprintActionStaminaCostType)
	{
	case EMVActionResourceCostType::PerSecond:
		return StatComponent->MaxStamina * SprintActionStaminaCost / 100.0f;
	case EMVActionResourceCostType::None:
	case EMVActionResourceCostType::Instant:
	case EMVActionResourceCostType::OnDemand:
	default:
		return 0.0f;
	}
}

float AMVPlayerCharacter::ResolveSprintMinRequiredStamina() const
{
	return SprintActionMinRequiredStamina;
}

float AMVPlayerCharacter::ResolveSprintResumeStaminaRatio() const
{
	const float RestartPercent = bHasSprintActionData
		? SprintActionRestartStaminaPercent
		: SprintResumeStaminaRatio * 100.0f;
	return FMath::Clamp(RestartPercent / 100.0f, 0.0f, 1.0f);
}

const FMVSprintActionRow* AMVPlayerCharacter::FindSprintActionRow() const
{
	if (SprintActionRow.DataTable && !SprintActionRow.RowName.IsNone())
	{
		if (!SprintActionRow.DataTable->GetRowStruct()
			|| !SprintActionRow.DataTable->GetRowStruct()->IsChildOf(FMVSprintActionRow::StaticStruct()))
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("SprintActionRow has invalid row struct. DataTable=%s RowStruct=%s Expected=MVSprintActionRow."),
				*GetNameSafe(SprintActionRow.DataTable),
				SprintActionRow.DataTable->GetRowStruct()
					? *SprintActionRow.DataTable->GetRowStruct()->GetName()
					: TEXT("None"));
			return nullptr;
		}

		return SprintActionRow.DataTable->FindRow<FMVSprintActionRow>(
			SprintActionRow.RowName,
			TEXT("MVPlayerCharacter"),
			false);
	}

	const UMVTableManager* TableManager = UMVTableManager::Get(this);
	const FName ActionTableName = ResolveSprintActionTableName();
	const FName ActionRowName = ResolveSprintActionRowName();
	return TableManager && !ActionTableName.IsNone() && !ActionRowName.IsNone()
		? TableManager->FindRow<FMVSprintActionRow>(ActionTableName, ActionRowName.ToString())
		: nullptr;
}

FName AMVPlayerCharacter::ResolveSprintActionTableName() const
{
	if (!SprintActionTableName.IsNone())
	{
		return SprintActionTableName;
	}

	return TEXT("Sprint");
}

FName AMVPlayerCharacter::ResolveSprintActionRowName() const
{
	if (!SprintActionRowName.IsNone())
	{
		return SprintActionRowName;
	}

	const FString CharacterIndexCodeToken = MVPlayerCharacterIndexCodeToTableToken(CharacterIndexCode);
	return CharacterIndexCodeToken.IsEmpty()
		? NAME_None
		: FName(*FString::Printf(TEXT("Sprint_%s_%02d"), *CharacterIndexCodeToken, FMath::Max(1, DefaultSprintRowIndex)));
}

void AMVPlayerCharacter::BindDamageHandlers()
{
	Super::BindDamageHandlers();
}

// Called every frame
void AMVPlayerCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (InteractionDetector)
	{
		InteractionDetector->Tick(DeltaTime);
	}

	if (SprintCamera)
	{
		SprintCamera->Tick(DeltaTime);
	}

	RefreshLockOnPawnRotationExtension();

	// TEMP [DodgeBlockTrace]
	if (const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		if (Anim->GetCurrentActiveMontage())
		{
			TraceDodgeBlock(TEXT("Tick"), nullptr, nullptr, FVector::ZeroVector);
		}
	}
}

void AMVPlayerCharacter::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse, const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);
	if (Cast<AMVEnemy>(Other))
	{
		TraceDodgeBlock(TEXT("Hit"), Other, OtherComp, HitNormal);
	}
}

void AMVPlayerCharacter::TraceDodgeBlock(const TCHAR* Tag, const AActor* Other, const UPrimitiveComponent* OtherComp, const FVector& Normal) const
{
	const AMVEnemy* Nearest = nullptr;
	float NearestDist = 400.0f;
	for (TActorIterator<AMVEnemy> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist2D(It->GetActorLocation(), GetActorLocation());
		if (D < NearestDist) { NearestDist = D; Nearest = *It; }
	}
	if (!Nearest) { return; }
	const UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* M = Anim ? Anim->GetCurrentActiveMontage() : nullptr;
	const FVector ToEnemy = (Nearest->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
	const FVector Vel = GetVelocity();
	const float Radial = FVector::DotProduct(Vel, ToEnemy);
	UE_LOG(LogTemp, Log, TEXT("[DodgeBlockTrace] F=%llu %s Montage=%s T=%.2f Dist=%.1f Loc=%s Yaw=%.1f EnemyYaw=%.1f Vel2D=%.0f Radial=%.0f RM=%d Other=%s Comp=%s Normal=%s"),
		GFrameCounter, Tag, *GetNameSafe(M), (Anim && M) ? Anim->Montage_GetPosition(M) : -1.0f, NearestDist,
		*GetActorLocation().ToCompactString(), GetActorRotation().Yaw, Nearest->GetActorRotation().Yaw, Vel.Size2D(), Radial,
		GetCharacterMovement() ? GetCharacterMovement()->HasAnimRootMotion() : 0, *GetNameSafe(Other), *GetNameSafe(OtherComp), *Normal.ToCompactString());
}

bool AMVPlayerCharacter::TryInteract()
{
	return InteractionDetector ? InteractionDetector->TryInteract() : false;
}

bool AMVPlayerCharacter::TryUseConsumable()
{
	return PlayerConsumable ? PlayerConsumable->TryUseHealingPotion() : false;
}

bool AMVPlayerCharacter::SelectNextInteractable()
{
	return InteractionDetector ? InteractionDetector->SelectNextInteractable() : false;
}

bool AMVPlayerCharacter::SelectPreviousInteractable()
{
	return InteractionDetector ? InteractionDetector->SelectPreviousInteractable() : false;
}

void AMVPlayerCharacter::BeginLockOnPawnRotationSuppression()
{
	++LockOnPawnRotationSuppressionCount;
	RefreshLockOnPawnRotationExtension();
}

void AMVPlayerCharacter::EndLockOnPawnRotationSuppression()
{
	LockOnPawnRotationSuppressionCount = FMath::Max(0, LockOnPawnRotationSuppressionCount - 1);
	RefreshLockOnPawnRotationExtension();
}

void AMVPlayerCharacter::SetLocomotionStance(UMVLocomotionStanceData* NewStance)
{
	CurrentLocomotionStance = NewStance;
}

void AMVPlayerCharacter::RefreshLockOnPawnRotationExtension()
{
	ULockOnTargetComponent* LockOnTargetComponent = FindComponentByClass<ULockOnTargetComponent>();
	UPawnRotationExtension* PawnRotationExtension = LockOnTargetComponent
		? Cast<UPawnRotationExtension>(LockOnTargetComponent->FindExtensionByClass(UPawnRotationExtension::StaticClass()))
		: nullptr;
	if (!PawnRotationExtension)
	{
		return;
	}

	const bool bShouldTick = LockOnTargetComponent->IsTargetLocked()
		&& !ShouldSuppressLockOnPawnRotation();
	PawnRotationExtension->SetTickEnabled(bShouldTick);
}

bool AMVPlayerCharacter::ShouldSuppressLockOnPawnRotation() const
{
	return LockOnPawnRotationSuppressionCount > 0
		|| Gait == EGait::Sprinting
		|| (ActionComponent && ActionComponent->IsActionRunning());
}

bool AMVPlayerCharacter::ShouldPauseSprintStaminaDrain() const
{
	if (ActionComponent && ActionComponent->IsActionRunning())
	{
		return true;
	}

	return bIsSprintPivotActive;
}

bool AMVPlayerCharacter::CanRecoverStamina() const
{
	const bool bActionRunning = ActionComponent && ActionComponent->IsActionRunning();
	return (bIsSprintPivotActive && !bActionRunning) || Super::CanRecoverStamina();
}

void AMVPlayerCharacter::UpdateSprintPivotState()
{
	const UCharacterMovementComponent* MovementComponent = GetCharacterMovement();
	const bool bActionRunning = ActionComponent && ActionComponent->IsActionRunning();
	if (!MovementComponent || Gait != EGait::Sprinting || !bHasMovementInput || bActionRunning)
	{
		bIsSprintPivotActive = false;
		return;
	}

	const FVector Acceleration2D = MovementComponent->GetCurrentAcceleration().GetSafeNormal2D();
	if (Acceleration2D.IsNearlyZero())
	{
		bIsSprintPivotActive = false;
		return;
	}

	const FVector Velocity2D(MovementComponent->Velocity.X, MovementComponent->Velocity.Y, 0.0f);
	const FVector VelocityDirection2D = Velocity2D.GetSafeNormal();
	const float VelocityDot = VelocityDirection2D.IsNearlyZero()
		? 0.0f
		: FVector::DotProduct(Acceleration2D, VelocityDirection2D);
	if (VelocityDot < MVPlayerSprintPivotEnterDot)
	{
		bIsSprintPivotActive = true;
		return;
	}

	// 반전 몽타주 루트 모션의 감속·정지·재가속 구간 유지, 입력 방향 정렬과 질주 속도 복귀 시 해제
	if (bIsSprintPivotActive
		&& VelocityDot > MVPlayerSprintPivotExitDot
		&& Velocity2D.Size() >= MovementComponent->GetMaxSpeed() * MVPlayerSprintPivotExitSpeedRatio)
	{
		bIsSprintPivotActive = false;
	}
}
