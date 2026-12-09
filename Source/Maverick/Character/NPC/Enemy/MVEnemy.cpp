// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/NPC/Enemy/MVEnemy.h"

#include "AI/Controller/MVAIController.h"
#include "Components/MVCombatSpacingComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "LockOnTargetComponent.h"
#include "UI/World/MVMonsterHPBarWidget.h"
#include "Engine/World.h"
#include "Tags/MVGameplayTags.h"
#include "TimerManager.h"
#include "UI/HUD/MVMainHUDWidget.h"
#include "UI/System/MVUISubsystem.h"

AMVEnemy::AMVEnemy()
{
	CharacterIndexCode = MVGameplayTags::Character_NPC_Enemy_E1;
	CombatSpacing = CreateDefaultSubobject<UMVCombatSpacingComponent>(TEXT("CombatSpacing"));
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

bool AMVEnemy::IsEngagedWithPlayer(const APawn* PlayerPawn, bool& bOutLockedOn) const
{
	const ULockOnTargetComponent* LockOn = PlayerPawn ? PlayerPawn->FindComponentByClass<ULockOnTargetComponent>() : nullptr;
	bOutLockedOn = LockOn && LockOn->IsTargetLocked() && LockOn->GetTargetActor() == this;
	if (!PlayerPawn)
	{
		return false;
	}
	// 피격도 교전 시작으로 본다. AI 대상이 없는 적·수동 시험 중인 보스 포함
	constexpr double EnemyEngagementAfterPlayerHitSeconds = 5.0;
	const bool bRecentlyHitByPlayer = LastPlayerHitTime >= 0.0
		&& GetWorld()->GetTimeSeconds() - LastPlayerHitTime < EnemyEngagementAfterPlayerHitSeconds;
	const AMVAIController* AI = Cast<AMVAIController>(GetController());
	const bool bAITargetsPlayer = AI && AI->TargetActor == PlayerPawn;
	return bOutLockedOn || bAITargetsPlayer || AttackTarget == PlayerPawn || bRecentlyHitByPlayer;
}

void AMVEnemy::BindBossHUDToMainHUD()
{
	if (!StatComponent || StatComponent->IsDead())
	{
		HideBoundBossHUD();
		return;
	}

	UGameInstance* GameInstance = GetGameInstance();
	UMVUISubsystem* UISubsystem = GameInstance ? GameInstance->GetSubsystem<UMVUISubsystem>() : nullptr;
	UMVMainHUDWidget* MainHUD = UISubsystem ? Cast<UMVMainHUDWidget>(UISubsystem->GetMainHUD()) : nullptr;
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	bool bLockedOn = false;
	const bool bEngaged = IsEngagedWithPlayer(Player ? Player->GetPawn() : nullptr, bLockedOn);
	const bool bShowing = MainHUD && MainHUD->IsShowingBoss(StatComponent);

	// 교전이 끝나면 숨기고 갱신 타이머는 유지
	if (!bEngaged)
	{
		if (UMVMainHUDWidget* HUD = BoundBossHUD.Get()) HUD->HideBossHPBarFor(StatComponent);
		BoundBossHUD.Reset();
		return;
	}
	// HUD가 다른 보스로 바뀌었거나 초기화됐으면 다시 연결
	if (MainHUD && !bShowing && MainHUD->TryShowMainBoss(StatComponent, FText::FromString(GetName())))
	{
		BoundBossHUD = MainHUD;
	}
}

void AMVEnemy::RefreshMonsterHealthBar()
{
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	bool bLockedOn = false;
	const bool bShow = StatComponent && !StatComponent->IsDead()
		&& IsEngagedWithPlayer(Player ? Player->GetPawn() : nullptr, bLockedOn);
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
