#include "Components/MVCombatSpacingComponent.h"

#include "Character/NPC/Enemy/MVEnemy.h"
#include "Components/CapsuleComponent.h"
#include "Components/MVStatComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"

UMVCombatSpacingComponent::UMVCombatSpacingComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UMVCombatSpacingComponent::BeginPlay()
{
	Super::BeginPlay();
	const AMVCharacterBase* Character = Cast<AMVCharacterBase>(GetOwner());
	if (!Character)
	{
		return;
	}
	if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
	{
		Movement->ProcessRootMotionPostConvertToWorld.BindUObject(this, &ThisClass::ClampRootMotionToTarget);
	}
	if (Character->StatComponent)
	{
		Character->StatComponent->OnDead.AddUniqueDynamic(this, &ThisClass::HandleOwnerDead);
	}
	CreateBarrier();
}

void UMVCombatSpacingComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const AMVCharacterBase* Character = Cast<AMVCharacterBase>(GetOwner()))
	{
		if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
			Movement && Movement->ProcessRootMotionPostConvertToWorld.IsBoundToObject(this))
		{
			Movement->ProcessRootMotionPostConvertToWorld.Unbind();
		}
		if (Character->StatComponent)
		{
			Character->StatComponent->OnDead.RemoveDynamic(this, &ThisClass::HandleOwnerDead);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void UMVCombatSpacingComponent::CreateBarrier()
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	UCapsuleComponent* OwnerCapsule = Character ? Character->GetCapsuleComponent() : nullptr;
	if (!OwnerCapsule || ExtraGap <= 0.0f || Barrier)
	{
		return;
	}

	// 소유 캡슐 반경에 ExtraGap을 더한 캡슐. 상대 캡슐과 합치면 두 캡슐 반경 합 + ExtraGap에서 Pawn 이동이 멈춘다
	Barrier = NewObject<UCapsuleComponent>(GetOwner(), TEXT("CombatSpacingBarrier"), RF_Transient);
	Barrier->SetupAttachment(OwnerCapsule);
	const float Radius = OwnerCapsule->GetUnscaledCapsuleRadius() + ExtraGap / FMath::Max(OwnerCapsule->GetShapeScale(), KINDA_SMALL_NUMBER);
	Barrier->InitCapsuleSize(Radius, FMath::Max(Radius, OwnerCapsule->GetUnscaledCapsuleHalfHeight()));
	Barrier->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Barrier->SetCollisionObjectType(ECC_WorldDynamic);
	Barrier->SetCollisionResponseToAllChannels(ECR_Ignore);
	Barrier->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Barrier->SetGenerateOverlapEvents(false);
	Barrier->SetCanEverAffectNavigation(false);
	Barrier->SetHiddenInGame(true);
	Barrier->RegisterComponent();
}

void UMVCombatSpacingComponent::HandleOwnerDead()
{
	if (Barrier)
	{
		Barrier->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

const ACharacter* UMVCombatSpacingComponent::GetSpacingTarget(float& OutStopDistance) const
{
	const AMVEnemy* Enemy = Cast<AMVEnemy>(GetOwner());
	const ACharacter* Target = Enemy ? Cast<ACharacter>(Enemy->AttackTarget.Get()) : nullptr;
	if (!Target || !Enemy->GetCapsuleComponent() || !Target->GetCapsuleComponent())
	{
		return nullptr;
	}
	OutStopDistance = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius()
		+ Target->GetCapsuleComponent()->GetScaledCapsuleRadius() + ExtraGap + ContactMargin;
	return Target;
}

void UMVCombatSpacingComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Barrier || !Barrier->IsCollisionEnabled())
	{
		return;
	}
	float StopDistance = 0.0f;
	const ACharacter* Target = GetSpacingTarget(StopDistance);
	if (!Target)
	{
		return;
	}

	FVector FromTarget = GetOwner()->GetActorLocation() - Target->GetActorLocation();
	FromTarget.Z = 0.0f;
	const float Distance = FromTarget.Size();
	// 결계 접촉 거리(StopDistance - ContactMargin)보다 안쪽이면 상대가 갇힌 상태. 소유자를 StopDistance까지 물린다
	if (Distance <= KINDA_SMALL_NUMBER || Distance >= StopDistance - ContactMargin * 0.5f)
	{
		return;
	}
	GetOwner()->AddActorWorldOffset(FromTarget / Distance * (StopDistance - Distance), true);
}

FTransform UMVCombatSpacingComponent::ClampRootMotionToTarget(
	const FTransform& RootMotion, UCharacterMovementComponent* Movement, float DeltaSeconds) const
{
	const AMVEnemy* Enemy = Cast<AMVEnemy>(GetOwner());
	float StopDistance = 0.0f;
	const ACharacter* Target = GetSpacingTarget(StopDistance);
	if (!Target)
	{
		return RootMotion;
	}

	FVector ToTarget = Target->GetActorLocation() - Enemy->GetActorLocation();
	ToTarget.Z = 0.0f;
	const float Distance = ToTarget.Size();
	if (Distance <= KINDA_SMALL_NUMBER)
	{
		return RootMotion;
	}

	const FVector Direction = ToTarget / Distance;
	FVector Translation = RootMotion.GetTranslation();
	const float Toward = FVector::DotProduct(Translation, Direction);
	const float Allowed = FMath::Max(0.0f, Distance - StopDistance);
	if (Toward <= Allowed)
	{
		return RootMotion;
	}

	// 대상 쪽으로 더 들어가는 만큼만 제거해 StopDistance에 멈춘다
	Translation -= Direction * (Toward - Allowed);
	FTransform Result = RootMotion;
	Result.SetTranslation(Translation);
	return Result;
}

float UMVCombatSpacingComponent::GetActiveBarrierRadius() const
{
	return Barrier && Barrier->IsCollisionEnabled() ? Barrier->GetScaledCapsuleRadius() : 0.0f;
}

FTransform UMVCombatSpacingComponent::RedirectRootMotionAroundBarriers(const ACharacter& Mover, const FTransform& RootMotion)
{
	const UCapsuleComponent* MoverCapsule = Mover.GetCapsuleComponent();
	FVector Translation = RootMotion.GetTranslation();
	FVector Planar(Translation.X, Translation.Y, 0.0f);
	const float Speed = Planar.Size();
	if (!MoverCapsule || Speed <= KINDA_SMALL_NUMBER)
	{
		return RootMotion;
	}

	bool bChanged = false;
	for (TActorIterator<AMVEnemy> It(Mover.GetWorld()); It; ++It)
	{
		const UMVCombatSpacingComponent* Spacing = It->CombatSpacing;
		const float BarrierRadius = Spacing ? Spacing->GetActiveBarrierRadius() : 0.0f;
		if (BarrierRadius <= 0.0f)
		{
			continue;
		}

		FVector ToEnemy = It->GetActorLocation() - Mover.GetActorLocation();
		ToEnemy.Z = 0.0f;
		const float Distance = ToEnemy.Size();
		const float ContactDistance = BarrierRadius + MoverCapsule->GetScaledCapsuleRadius() + ContactMargin;
		if (Distance <= KINDA_SMALL_NUMBER || Distance > ContactDistance + Speed)
		{
			continue;
		}

		const FVector Direction = ToEnemy / Distance;
		const float Inward = FVector::DotProduct(Planar, Direction);
		const float Allowed = FMath::Max(0.0f, Distance - ContactDistance);
		if (Inward <= Allowed)
		{
			continue;
		}

		// 결계 접촉 직전까지만 들어가고, 남는 이동량은 원래 옆 방향으로 돌려 전체 속도를 유지한다
		const FVector Tangent = Planar - Direction * Inward;
		const float TangentSize = Tangent.Size();
		if (TangentSize < Speed * 0.1f)
		{
			Planar -= Direction * (Inward - Allowed);
		}
		else
		{
			const float TangentLength = FMath::Sqrt(FMath::Max(0.0f, FMath::Square(Speed) - FMath::Square(Allowed)));
			Planar = Direction * Allowed + Tangent / TangentSize * TangentLength;
		}
		bChanged = true;
	}

	if (!bChanged)
	{
		return RootMotion;
	}
	FTransform Result = RootMotion;
	Result.SetTranslation(FVector(Planar.X, Planar.Y, Translation.Z));
	return Result;
}
