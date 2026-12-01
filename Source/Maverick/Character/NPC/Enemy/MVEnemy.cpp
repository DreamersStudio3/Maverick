// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/NPC/Enemy/MVEnemy.h"

#include "AI/Controller/MVAIController.h"
#include "Components/MVStatComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "LockOnTargetComponent.h"
#include "UI/World/MVMonsterHPBarWidget.h"
#include "Engine/World.h"
#include "Tags/MVGameplayTags.h"
#include "TargetComponent.h"
#include "TimerManager.h"
#include "UI/HUD/MVMainHUDWidget.h"
#include "UI/System/MVUISubsystem.h"

AMVEnemy::AMVEnemy()
{
	CreateDefaultSubobject<UTargetComponent>(TEXT("TargetComponent"));
	CharacterIndexCode = MVGameplayTags::Character_NPC_Enemy_E1;
}

void AMVEnemy::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	static const FName MainBossTag(TEXT("MainBoss"));
	const bool bMainBoss = ActorHasTag(MainBossTag);
	FTimerDelegate RefreshHealth = bMainBoss
		? FTimerDelegate::CreateUObject(this, &ThisClass::BindBossHUDToMainHUD)
		: FTimerDelegate::CreateUObject(this, &ThisClass::RefreshMonsterHealthBar);
	GetWorldTimerManager().SetTimer(HealthDisplayTimer, RefreshHealth, 0.1f, true, 0.0f);
}

FRotator AMVEnemy::GetTargetRotation() const
{
	FRotator TargetRotation = GetActorRotation();
	if (!IsValid(AttackTarget.Get()))
	{
		return TargetRotation;
	}

	FVector TargetDirection = AttackTarget->GetActorLocation() - GetActorLocation();
	TargetDirection.Z = 0.0f;
	if (!TargetDirection.IsNearlyZero())
	{
		TargetRotation.Yaw = TargetDirection.Rotation().Yaw;
	}

	return TargetRotation;
}

void AMVEnemy::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	HideBoundBossHUD();

	Super::EndPlay(EndPlayReason);
}

void AMVEnemy::BindBossHUDToMainHUD()
{
	const AMVAIController* AI = Cast<AMVAIController>(GetController());
	const APawn* Player = AI ? Cast<APawn>(AI->TargetActor) : nullptr;
	if (!StatComponent || StatComponent->IsDead())
	{
		HideBoundBossHUD();
		return;
	}
	// 플레이어를 대상으로 전투 중일 때만 화면 상단 체력 바에 표시. 갱신 타이머는 유지
	if (!Player || !Player->IsPlayerControlled())
	{
		if (UMVMainHUDWidget* HUD = BoundBossHUD.Get()) HUD->HideBossHPBarFor(StatComponent);
		BoundBossHUD.Reset();
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UMVUISubsystem* UISubsystem = GameInstance ? GameInstance->GetSubsystem<UMVUISubsystem>() : nullptr;
	UMVMainHUDWidget* MainHUD = UISubsystem ? Cast<UMVMainHUDWidget>(UISubsystem->GetMainHUD()) : nullptr;

	if (MainHUD && BoundBossHUD.Get() != MainHUD
		&& MainHUD->TryShowMainBoss(StatComponent, FText::FromString(GetName())))
	{
		BoundBossHUD = MainHUD;
	}
}

void AMVEnemy::RefreshMonsterHealthBar()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* PlayerPawn = Player ? Player->GetPawn() : nullptr;
	const ULockOnTargetComponent* LockOn = PlayerPawn ? PlayerPawn->FindComponentByClass<ULockOnTargetComponent>() : nullptr;
	const bool bLockedOn = LockOn && LockOn->IsTargetLocked() && LockOn->GetTargetActor() == this;
	// Damage also starts an encounter for enemies without an active AI target.
	constexpr double MonsterHealthAfterPlayerHitSeconds = 5.0;
	const bool bRecentlyHitByPlayer = LastPlayerHitTime >= 0.0
		&& GetWorld()->GetTimeSeconds() - LastPlayerHitTime < MonsterHealthAfterPlayerHitSeconds;
	const bool bFightingPlayer = PlayerPawn && (AttackTarget == PlayerPawn || bRecentlyHitByPlayer);
	const bool bShow = StatComponent && !StatComponent->IsDead() && (bLockedOn || bFightingPlayer);
	if (!MonsterHealthBar && bShow)
	{
		MonsterHealthBar = NewObject<UWidgetComponent>(this);
		MonsterHealthBar->SetupAttachment(GetRootComponent());
		MonsterHealthBar->SetWidgetSpace(EWidgetSpace::Screen);
		MonsterHealthBar->SetDrawAtDesiredSize(true);
		MonsterHealthBar->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		MonsterHealthBar->SetWidget(CreateWidget<UMVMonsterHPBarWidget>(Player));
		MonsterHealthBar->RegisterComponent();
	}
	if (MonsterHealthBar)
	{
		MonsterHealthBar->SetVisibility(bShow);
		if (bShow)
		{
			MonsterHealthBar->SetWorldLocation(UMVWorldWidgetBase::GetOverheadAnchor(*this));
			// Leave space above the bar for the prompt while the player is unlocked.
			MonsterHealthBar->SetPivot(FVector2D(0.5f, bLockedOn ? 1.0f : 0.0f));
			if (auto* Widget = Cast<UMVMonsterHPBarWidget>(MonsterHealthBar->GetUserWidgetObject()))
			{
				Widget->BindToActor(this);
			}
		}
	}
}

void AMVEnemy::HideBoundBossHUD()
{
	UWorld* World = GetWorld();
	if (World)
	{
		World->GetTimerManager().ClearTimer(HealthDisplayTimer);
	}

	if (World && World->bIsTearingDown)
	{
		BoundBossHUD.Reset();
		return;
	}

	if (MonsterHealthBar)
	{
		MonsterHealthBar->DestroyComponent();
		MonsterHealthBar = nullptr;
	}

	if (UMVMainHUDWidget* MainHUD = BoundBossHUD.Get())
	{
		MainHUD->HideBossHPBarFor(StatComponent);
	}

	BoundBossHUD.Reset();
}

void AMVEnemy::BindDamageHandlers()
{
	if (StatComponent)
	{
		OnDamaged.RemoveDynamic(StatComponent, &UMVStatComponent::HandleDamaged);
		OnDamaged.AddUniqueDynamic(StatComponent, &UMVStatComponent::HandleDamaged);

	}

	OnDamaged.RemoveDynamic(this, &AMVEnemy::HandleEnemyDamaged);
	OnDamaged.AddUniqueDynamic(this, &AMVEnemy::HandleEnemyDamaged);
}

void AMVEnemy::HandleEnemyDamaged(const FMVResolvedHitData& HitData)
{
	if (HitData.Attacker && HitData.Attacker->IsLocallyControlled() && HitData.Attacker->IsPlayerControlled()
		&& HitData.FinalDamage > 0.0f)
	{
		LastPlayerHitTime = GetWorld()->GetTimeSeconds();
	}
	OnEnemyDamaged.Broadcast(HitData);
}
