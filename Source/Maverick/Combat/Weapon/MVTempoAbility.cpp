#include "Combat/Weapon/MVTempoAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/NotifyStates/MVAnimNotifyState_RecoveryEscapeWindow.h"
#include "Animation/NotifyStates/MVAnimNotifyState_TempoDodgeWindow.h"
#include "Character/MVCharacterBase.h"
#include "Character/PC/MVPlayerCharacter.h"
#include "Character/PC/Dodge/MVPlayerDodge.h"
#include "Character/NPC/Enemy/MVEnemy.h"
#include "Combat/Common/MVHitResolverSubsystem.h"
#include "Combat/Weapon/MVWeaponSkillSupport.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/MVInputManagerComponent.h"
#include "Components/MVWeaponComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "DrawDebugHelpers.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
#include "GeometryCollection/GeometryCollectionComponent.h"
#include "HAL/IConsoleManager.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "LockOnTargetComponent.h"
#include "Sound/SoundCue.h"
#include "Tags/MVGameplayTags.h"
#include "TimerManager.h"

namespace
{
DEFINE_LOG_CATEGORY_STATIC(LogMVTempoImpact, Log, All);

// SC_Tempo*_Impact의 TempoImpact Switch 값. 값이 클수록 우선한다.
enum class EMVTempoSound : int32 { Miss, NormalNonEnemy, NormalEnemy, SweetNonEnemy, SweetEnemy };

void PlayTempoImpact(AMVCharacterBase* Owner, USoundCue* Cue, FVector Location, EMVTempoSound Result)
{
	if (!Owner || !Cue) return;
	UE_LOG(LogMVTempoImpact, Verbose, TEXT("TempoImpact Cue=%s Result=%d Location=%s"),
		*Cue->GetName(), static_cast<int32>(Result), *Location.ToCompactString());
	auto* Params = NewObject<UInitialActiveSoundParams>();
	Params->AudioParams.Emplace(TEXT("TempoImpact"), static_cast<int32>(Result));
	UGameplayStatics::PlaySoundAtLocation(Owner, Cue, Location, 1.f, 1.f, 0.f, nullptr, nullptr, Params);
}

bool AcceptsTempoObjectHit(const AActor& Actor, const UPrimitiveComponent& Component)
{
	return Actor.CanBeDamaged() && (Component.GetCollisionObjectType() == ECC_Destructible
		|| Component.IsA<UGeometryCollectionComponent>() || Actor.ActorHasTag(TEXT("Destructible")) || Actor.OnTakeAnyDamage.IsBound()
		|| Actor.GetClass()->IsFunctionImplementedInScript(TEXT("ReceiveAnyDamage")));
}

/** 후보 수집용 박스의 수평 반 크기. 대상 캡슐이 경계에 걸치는 경우를 위해 여유를 둔다. */
float GetBroadPhaseExtent(const FMVTempoImpactArea& Area)
{
	constexpr float Margin = 100.f;
	switch (Area.Shape)
	{
	case EMVTempoImpactShape::Rectangle:
		return static_cast<float>(FVector2D(Area.Length * 0.5f, Area.Width * 0.5f).Size()) + Margin;
	case EMVTempoImpactShape::Cone:
		return Area.Length + Margin;
	default:
		return Area.CircleRadius + Margin;
	}
}
}

UMVTempoAbility::UMVTempoAbility()
{
	DodgeWindowNotifyClass = UMVAnimNotifyState_TempoDodgeWindow::StaticClass();
}

void UMVTempoAbility::StartAbility_Implementation(int32 AbilityIndex)
{
	AMVCharacterBase* Owner = GetOwnerCharacter();
	if (!Owner || bAbilityActive) return;
	Super::StartAbility_Implementation(AbilityIndex);
	Origin = Owner->GetActorLocation();
	Facing = FRotator(0.f, Owner->GetActorRotation().Yaw, 0.f).Quaternion();
	HitActors.Reset();
}

void UMVTempoAbility::BeginImpact(const FMVTempoImpactArea& Area, USoundCue* Cue)
{
	// 판정이 시작되면 그 방향으로 고정한다.
	bLockOnAimOpen = false;
	CheckImpact(Area, Cue, true);
}

void UMVTempoAbility::TickImpact(const FMVTempoImpactArea& Area)
{
	CheckImpact(Area, nullptr, false);
}

FVector UMVTempoAbility::GetAreaCenter(const FMVTempoImpactArea& Area) const
{
	const FVector Forward = Facing.GetForwardVector();
	switch (Area.Shape)
	{
	case EMVTempoImpactShape::Rectangle:
		return Origin + Forward * (Area.Length * 0.5f);
	case EMVTempoImpactShape::Cone:
		return Origin;
	default:
		return Origin + Forward * Area.CircleOffset;
	}
}

FVector UMVTempoAbility::GetMissSoundLocation(const FMVTempoImpactArea& Area) const
{
	const FVector Forward = Facing.GetForwardVector();
	return Area.Shape == EMVTempoImpactShape::Circle
		? Origin + Forward * Area.CircleOffset
		: Origin + Forward * Area.Length;
}

UMVTempoAbility::EZone UMVTempoAbility::ClassifyPoint(const FMVTempoImpactArea& Area, const FVector& Point, float Radius) const
{
	// 시작 자세 기준 로컬 좌표. X 전방, Y 측면. Radius는 대상 캡슐 반지름으로, 경계에 걸쳐도 맞은 것으로 본다.
	const FVector Local = Facing.UnrotateVector(Point - Origin);
	const double SweetStart = Area.Length - FMath::Min(Area.SweetDepth, Area.Length);
	switch (Area.Shape)
	{
	case EMVTempoImpactShape::Rectangle:
	{
		if (Local.X < -Radius || Local.X > Area.Length + Radius || FMath::Abs(Local.Y) > Area.Width * 0.5 + Radius)
			return EZone::None;
		return Local.X + Radius >= SweetStart ? EZone::Sweet : EZone::Normal;
	}
	case EMVTempoImpactShape::Cone:
	{
		const double Distance = FVector2D(Local.X, Local.Y).Size();
		if (Distance > Area.Length + Radius) return EZone::None;
		if (Distance > Radius)
		{
			const double Angle = FMath::Atan2(FMath::Abs(Local.Y), Local.X);
			const double HalfAngle = FMath::DegreesToRadians(Area.ConeAngle * 0.5);
			const double Outside = Angle - HalfAngle;
			if (Outside > 0.0 && (Outside >= UE_HALF_PI || Distance * FMath::Sin(Outside) > Radius))
				return EZone::None;
		}
		return Distance + Radius >= SweetStart ? EZone::Sweet : EZone::Normal;
	}
	default:
	{
		const double Distance = FVector2D(Local.X - Area.CircleOffset, Local.Y).Size();
		if (Distance > Area.CircleRadius + Radius) return EZone::None;
		return Distance <= Area.SweetRadius + Radius ? EZone::Sweet : EZone::Normal;
	}
	}
}

void UMVTempoAbility::CheckImpact(const FMVTempoImpactArea& Area, USoundCue* Cue, bool bPlayResultSound)
{
	AMVCharacterBase* Owner = GetOwnerCharacter();
	if (!bAbilityActive || !IsValid(Owner) || !Owner->GetWorld() || Owner->IsActorBeingDestroyed()
		|| (Owner->StatComponent && Owner->StatComponent->IsDead())) return;
	UWorld* World = Owner->GetWorld();
	auto* Resolver = UMVHitResolverSubsystem::Get(World);
	const float Height = Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
#if WITH_EDITOR && ENABLE_DRAW_DEBUG
	static const auto* DebugDraw = IConsoleManager::Get().FindConsoleVariable(TEXT("maverick.WeaponSkillCone.DebugDraw"));
	if (World->WorldType == EWorldType::PIE && DebugDraw && DebugDraw->GetInt())
		DrawArea(*World, Area, Height);
#endif

	const FVector Center = GetAreaCenter(Area);
	const float Extent = GetBroadPhaseExtent(Area);
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MVTempoImpact), false, Owner);
	FCollisionObjectQueryParams Types(FCollisionObjectQueryParams::AllObjects);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, Facing, Types,
		FCollisionShape::MakeBox(FVector(Extent, Extent, Height * 2.f)), Query);

	// 판정 구간 첫 프레임의 결과로 사운드를 한 번만 낸다. 헛스윙도 구간 끝까지 기다리지 않는다.
	EMVTempoSound BestSound = EMVTempoSound::Miss;
	FVector BestLocation = GetMissSoundLocation(Area);
	const int32 Execution = GetAttackInstanceId();
	for (const auto& Overlap : Overlaps)
	{
		if (!bAbilityActive || GetAttackInstanceId() != Execution) return;
		AActor* Actor = Overlap.GetActor();
		UPrimitiveComponent* Part = Overlap.GetComponent();
		if (!IsValid(Actor) || !Part || Actor == Owner || Actor->IsOwnedBy(Owner) || HitActors.Contains(Actor)) continue;

		auto* Victim = Cast<AMVCharacterBase>(Actor);
		FVector Location = Part->Bounds.Origin;
		float Radius = 0.f;
		float TargetHalfHeight = 0.f;
		if (Victim)
		{
			Location = Victim->GetActorLocation();
			if (const UCapsuleComponent* Capsule = Victim->GetCapsuleComponent())
			{
				Radius = Capsule->GetScaledCapsuleRadius();
				TargetHalfHeight = Capsule->GetScaledCapsuleHalfHeight();
			}
		}
		else
		{
			FVector Closest;
			if (Part->GetClosestPointOnCollision(Center, Closest) >= 0.f) Location = Closest;
		}
		if (FMath::Abs(Location.Z - Origin.Z) > Height + TargetHalfHeight) continue;

		const EZone Zone = ClassifyPoint(Area, Location, Radius);
		if (Zone == EZone::None) continue;
		const bool bSweet = Zone == EZone::Sweet;
		const bool bEnemy = Actor->IsA<AMVEnemy>();
		if (Victim)
		{
			if (!Resolver || Victim->IsInvincible() || !Victim->StatComponent
				|| Victim->StatComponent->IsDead() || Victim->IsPlayerControlled()) continue;
			auto Request = UMVWeaponSkillSupport::MakeAreaHitRequest(*this, *Owner);
			Request.Victim = Victim;
			Request.HitLocation = Location;
			Request.HitReactionType = bSweet ? EMVActionHitReactionType::Airborne : EMVActionHitReactionType::Medium;
			FMVResolvedHitData Result;
			HitActors.Add(Actor);
			if (!Resolver->ResolveAttackHit(Request, Result))
			{
				if (!Result.bBlocked) HitActors.Remove(Actor);
				continue;
			}
		}
		else
		{
			if (!AcceptsTempoObjectHit(*Actor, *Part)) continue;
			HitActors.Add(Actor);
			const float Attack = Owner->WeaponComponent ? Owner->WeaponComponent->GetEquippedWeaponAttackPower() : 0.f;
			UGameplayStatics::ApplyDamage(Actor, Attack * AbilityData.DamageMultiplier, Owner->GetController(), Owner, nullptr);
		}

		const auto Sound = bSweet
			? (bEnemy ? EMVTempoSound::SweetEnemy : EMVTempoSound::SweetNonEnemy)
			: (bEnemy ? EMVTempoSound::NormalEnemy : EMVTempoSound::NormalNonEnemy);
		if (static_cast<int32>(Sound) > static_cast<int32>(BestSound))
		{
			BestSound = Sound;
			BestLocation = Location;
		}
	}

	if (bPlayResultSound) PlayTempoImpact(Owner, Cue, BestLocation, BestSound);
}

#if WITH_EDITOR && ENABLE_DRAW_DEBUG
void UMVTempoAbility::DrawArea(UWorld& World, const FMVTempoImpactArea& Area, float Height) const
{
	constexpr float Lifetime = 0.08f;
	const FVector Base = Origin - FVector(0.f, 0.f, Height * 0.9f);
	const auto ToWorld = [this, &Base](double X, double Y) { return Base + Facing.RotateVector(FVector(X, Y, 0.0)); };
	const auto Line = [&](const FVector& A, const FVector& B, const FColor& Color)
	{
		DrawDebugLine(&World, A, B, Color, false, Lifetime, 0, 3.f);
	};
	const auto Arc = [&](double CenterX, double Radius, double FromAngle, double ToAngle, const FColor& Color)
	{
		constexpr int32 Segments = 24;
		for (int32 Index = 0; Index < Segments; ++Index)
		{
			const double A0 = FMath::Lerp(FromAngle, ToAngle, double(Index) / Segments);
			const double A1 = FMath::Lerp(FromAngle, ToAngle, double(Index + 1) / Segments);
			Line(ToWorld(CenterX + Radius * FMath::Cos(A0), Radius * FMath::Sin(A0)),
				ToWorld(CenterX + Radius * FMath::Cos(A1), Radius * FMath::Sin(A1)), Color);
		}
	};
	const double SweetStart = Area.Length - FMath::Min(Area.SweetDepth, Area.Length);
	switch (Area.Shape)
	{
	case EMVTempoImpactShape::Rectangle:
	{
		const double W = Area.Width * 0.5;
		Line(ToWorld(0, -W), ToWorld(Area.Length, -W), FColor::Cyan);
		Line(ToWorld(0, W), ToWorld(Area.Length, W), FColor::Cyan);
		Line(ToWorld(0, -W), ToWorld(0, W), FColor::Cyan);
		Line(ToWorld(Area.Length, -W), ToWorld(Area.Length, W), FColor::Yellow);
		Line(ToWorld(SweetStart, -W), ToWorld(SweetStart, W), FColor::Yellow);
		break;
	}
	case EMVTempoImpactShape::Cone:
	{
		const double Half = FMath::DegreesToRadians(Area.ConeAngle * 0.5);
		Line(ToWorld(0, 0), ToWorld(Area.Length * FMath::Cos(Half), Area.Length * FMath::Sin(Half)), FColor::Cyan);
		Line(ToWorld(0, 0), ToWorld(Area.Length * FMath::Cos(Half), -Area.Length * FMath::Sin(Half)), FColor::Cyan);
		Arc(0, Area.Length, -Half, Half, FColor::Yellow);
		Arc(0, SweetStart, -Half, Half, FColor::Yellow);
		break;
	}
	default:
		Arc(Area.CircleOffset, Area.CircleRadius, -UE_PI, UE_PI, FColor::Cyan);
		Arc(Area.CircleOffset, Area.SweetRadius, -UE_PI, UE_PI, FColor::Yellow);
		break;
	}
}
#endif

void UMVTempoAbility::HandleActionStarted(UAnimMontage* Montage)
{
	StopCast();
	AMVCharacterBase* Owner = GetOwnerCharacter();
	USkeletalMeshComponent* Mesh = Owner ? Owner->GetMesh() : nullptr;
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	FAnimMontageInstance* Instance = AnimInstance && Montage ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance) return;

	if (bPlayInPlace)
	{
		// 루트는 고정된 채 재생되고 추출된 이동만 버린다. 인스턴스가 끝나면 함께 사라지므로 Pop은 필요 없다.
		Instance->PushDisableRootMotion();
		if (UCharacterMovementComponent* Movement = Owner->GetCharacterMovement())
			Movement->StopMovementImmediately();
	}

	CastAnimInstance = AnimInstance;
	CastMontageInstanceId = Instance->GetInstanceID();
	CastRotation = FRotator(0.f, Owner->GetActorRotation().Yaw, 0.f);
	bLockOnAimOpen = bLockCastTransform && LockOnAimTurnRate > 0.f;
	bCastDodgeUsed = false;

	// 루트 모션이 꺼지면 몽타주가 속도를 덮어쓰지 않으므로 입력 이동·회전을 액션 동안 직접 막는다.
	if (bLockCastTransform && Owner->ActionComponent)
		Owner->ActionComponent->SetActiveActionLocomotionRestricted(Owner->ActionComponent->GetActiveActionInstanceId(), true);

	UMVInputManagerComponent* InputManager = Owner->InputManagerComponent;
	CastInputManager = InputManager;
	DodgeWindows.Reset();
	if (bAllowDodgeDuringCast)
	{
		if (UClass* WindowClass = DodgeWindowNotifyClass.Get())
		{
			for (const FAnimNotifyEvent& Event : Montage->Notifies)
			{
				if (Event.NotifyStateClass && Event.NotifyStateClass->IsA(WindowClass))
					DodgeWindows.Emplace(Event.GetTriggerTime(), Event.GetEndTriggerTime());
			}
		}
	}
	if (InputManager && !DodgeWindows.IsEmpty())
		InputManager->RegisterActionInputHandler(this, MVActionInputHandlerPriorities::Dodge + 10);

	if (InputManager && EscapeWindowLeadTime > 0.f)
	{
		const float StartPosition = Instance->GetPosition();
		const FAnimNotifyEvent* EscapeNotify = nullptr;
		for (const FAnimNotifyEvent& Event : Montage->Notifies)
		{
			if (Event.NotifyStateClass && Event.NotifyStateClass->IsA<UMVAnimNotifyState_RecoveryEscapeWindow>()
				&& Event.GetTriggerTime() > StartPosition
				&& (!EscapeNotify || Event.GetTriggerTime() < EscapeNotify->GetTriggerTime()))
			{
				EscapeNotify = &Event;
			}
		}
		if (EscapeNotify)
		{
			bEscapeScheduled = true;
			EscapeNotifyPosition = EscapeNotify->GetTriggerTime();
			EscapeNotifyEndPosition = EscapeNotify->GetEndTriggerTime();
			EscapeOpenPosition = FMath::Max(StartPosition, EscapeNotifyPosition - EscapeWindowLeadTime);
			bEscapeOpenedEarly = false;
		}
	}

	CastTickTimer = Owner->GetWorldTimerManager().SetTimerForNextTick(this, &UMVTempoAbility::TickCast);
}

void UMVTempoAbility::TickLockOnCastAim(const float DeltaSeconds)
{
	AMVCharacterBase* Owner = bLockOnAimOpen ? GetOwnerCharacter() : nullptr;
	if (!Owner)
	{
		return;
	}

	const ULockOnTargetComponent* LockOn = Owner->FindComponentByClass<ULockOnTargetComponent>();
	const AActor* Target = LockOn && LockOn->IsTargetLocked() ? LockOn->GetTargetActor() : nullptr;
	const FVector ToTarget = Target ? (Target->GetActorLocation() - Owner->GetActorLocation()).GetSafeNormal2D() : FVector::ZeroVector;
	if (ToTarget.IsNearlyZero())
	{
		return;
	}

	// 루트 모션 회전이 꺼진 제자리 시전이라 시전 방향 자체를 등속으로 돌려 자연스럽게 조준한다.
	CastRotation.Yaw = FMath::FixedTurn(CastRotation.Yaw, ToTarget.Rotation().Yaw, LockOnAimTurnRate * DeltaSeconds);
	Owner->SetActorRotation(CastRotation);
}

void UMVTempoAbility::TickCast()
{
	CastTickTimer.Invalidate();
	const int32 MontageInstanceId = CastMontageInstanceId;
	AMVCharacterBase* Owner = GetOwnerCharacter();
	UAnimInstance* AnimInstance = CastAnimInstance.Get();
	FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetMontageInstanceForID(MontageInstanceId) : nullptr;
	if (!Owner || !Instance || Instance->IsStopped())
	{
		StopCast();
		return;
	}

	// ANS_RotateActor 같은 회전 노티파이보다 늦게 돌아 시전 방향을 끝까지 유지한다.
	if (bLockCastTransform && !Owner->GetActorRotation().Equals(CastRotation, 0.01f))
		Owner->SetActorRotation(CastRotation);

	// 히트스톱으로 몽타주가 느려져도 어긋나지 않게 월드 시간이 아니라 몽타주 위치로 판단한다.
	UMVInputManagerComponent* InputManager = CastInputManager.Get();
	const float Position = Instance->GetPosition();
	if (bEscapeScheduled && InputManager)
	{
		if (!bEscapeOpenedEarly)
		{
			if (Position >= EscapeNotifyPosition)
			{
				bEscapeScheduled = false;
			}
			else if (Position >= EscapeOpenPosition)
			{
				bEscapeOpenedEarly = true;
				InputManager->BeginEarlyRecoveryEscapeWindow();
				// 버퍼 입력이 곧바로 다음 액션을 시작했으면 그쪽에서 상태를 이미 정리했다.
				if (CastMontageInstanceId != MontageInstanceId) return;
			}
		}
		else if (!InputManager->IsEarlyRecoveryEscapeWindowPending())
		{
			// 노티파이 Begin이 앞당겨 연 window를 이어받았다.
			bEscapeOpenedEarly = false;
			bEscapeScheduled = false;
		}
		else if (Position >= EscapeNotifyEndPosition)
		{
			StopEarlyEscapeWindow();
		}
	}

	CastTickTimer = Owner->GetWorldTimerManager().SetTimerForNextTick(this, &UMVTempoAbility::TickCast);
}

bool UMVTempoAbility::TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput)
{
	if (!ActionInputTag.MatchesTagExact(MVGameplayTags::Action_Input_Dodge)
		|| CastMontageInstanceId == INDEX_NONE || bCastDodgeUsed || !bAllowDodgeDuringCast)
		return false;

	// escape window가 열린 뒤에는 일반 회피가 Tempo를 끊고 나가도록 넘긴다.
	UMVInputManagerComponent* InputManager = CastInputManager.Get();
	if (!InputManager || InputManager->IsRecoveryEscapeWindowOpen()) return false;

	AMVCharacterBase* Owner = GetOwnerCharacter();
	UAnimInstance* AnimInstance = CastAnimInstance.Get();
	FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetMontageInstanceForID(CastMontageInstanceId) : nullptr;
	UCharacterMovementComponent* Movement = Owner ? Owner->GetCharacterMovement() : nullptr;
	if (!Instance || Instance->IsStopped() || !Movement) return false;

	// 몽타주의 회피 허용 노티파이 구간 밖이면 입력을 넘긴다.
	const float Position = Instance->GetPosition();
	if (!DodgeWindows.ContainsByPredicate([Position](const FVector2f& Window)
		{ return Position >= Window.X && Position <= Window.Y; }))
		return false;

	// 회피 row 선택·스태미나는 일반 회피 규칙을 그대로 쓴다. 스태미나가 없으면 입력을 넘겨 버퍼에 남긴다.
	auto* Player = Cast<AMVPlayerCharacter>(Owner);
	UMVPlayerDodge* Dodge = Player ? Player->Dodge.Get() : nullptr;
	FMVDodgeMotion Motion;
	if (!Dodge || !Dodge->TryConsumeDodgeMotion(ControllerSpaceInput, bHasMovementInput, Motion))
	{
		UE_LOG(LogMVTempoImpact, Verbose, TEXT("Tempo cast dodge rejected. Owner=%s"), *GetNameSafe(Owner));
		return false;
	}

	const float Duration = FMath::Max(DodgeDuration, 0.01f);
	TSharedPtr<FRootMotionSource_ConstantForce> Dash = MakeShared<FRootMotionSource_ConstantForce>();
	Dash->InstanceName = TEXT("MVTempoDodge");
	Dash->Priority = 500;
	Dash->AccumulateMode = ERootMotionAccumulateMode::Override;
	Dash->Force = Motion.Direction * (DodgeDistance / Duration);
	Dash->Duration = Duration;
	Dash->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
	Dash->Settings.UnSetFlag(ERootMotionSourceSettingsFlags::DisablePartialEndTick);
	Dash->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::SetVelocity;
	Dash->FinishVelocityParams.SetVelocity = FVector::ZeroVector;
	Movement->ApplyRootMotionSource(Dash);
	bCastDodgeUsed = true;

	// 회피 몽타주의 Invincible 노티파이 구간을 같은 시간에 건다. 시전이 끊겨도 끝은 항상 오도록 타이머로 둔다.
	if (Motion.HasInvincibility())
	{
		const float Start = Motion.InvincibleStart;
		const float End = Motion.InvincibleEnd;
		TWeakObjectPtr<AMVCharacterBase> WeakOwner = Owner;
		FTimerManager& Timers = Owner->GetWorldTimerManager();
		FTimerHandle EndHandle;
		if (Start <= 0.f)
		{
			Owner->BeginInvincibility();
		}
		else
		{
			FTimerHandle StartHandle;
			Timers.SetTimer(StartHandle, [WeakOwner] { if (AMVCharacterBase* Character = WeakOwner.Get()) Character->BeginInvincibility(); },
				Start, false);
		}
		Timers.SetTimer(EndHandle, [WeakOwner] { if (AMVCharacterBase* Character = WeakOwner.Get()) Character->EndInvincibility(); },
			FMath::Max(End, Start + 0.01f), false);
	}
	return true;
}

void UMVTempoAbility::StopEarlyEscapeWindow()
{
	if (bEscapeOpenedEarly)
	{
		if (UMVInputManagerComponent* InputManager = CastInputManager.Get())
			InputManager->CancelEarlyRecoveryEscapeWindow();
	}
	bEscapeOpenedEarly = false;
	bEscapeScheduled = false;
}

void UMVTempoAbility::StopCast()
{
	StopEarlyEscapeWindow();
	if (UMVInputManagerComponent* InputManager = CastInputManager.Get())
		InputManager->UnregisterActionInputHandler(this);
	if (AMVCharacterBase* Owner = GetOwnerCharacter())
		Owner->GetWorldTimerManager().ClearTimer(CastTickTimer);
	CastTickTimer.Invalidate();
	CastAnimInstance.Reset();
	CastInputManager.Reset();
	CastMontageInstanceId = INDEX_NONE;
	bLockOnAimOpen = false;
	bCastDodgeUsed = false;
	DodgeWindows.Reset();
}
