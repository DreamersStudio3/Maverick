// Fill out your copyright notice in the Description page of Project Settings.


#include "Components/MVHitReaction.h"


#include "Chooser.h"
#include "ChooserFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/MVActionComponent.h"
#include "Components/MVStatComponent.h"
#include "Components/MVInputManagerComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Character/MVCharacterBase.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Tables/MVHitReactionActionTableTypes.h"
#include "Tags/MVGameplayTags.h"

// Sets default values for this component's properties
UMVHitReaction::UMVHitReaction()
{
	// Set this component to be initialized when the game starts, and to be ticked every frame.  You can turn these features
	// off to improve performance if you don't need them.
	PrimaryComponentTick.bCanEverTick = false;

	// Manny(PA_Mannequin) 물리 바디 기준. Hitreact_Content BPC_HitreactSystem의 Body Part Map과 같은 본 목록
	BoneBodyParts =
	{
		{ TEXT("head"), EMVHitBodyPart::Head },
		{ TEXT("neck_01"), EMVHitBodyPart::Head },
		{ TEXT("neck_02"), EMVHitBodyPart::Head },
		{ TEXT("spine_04"), EMVHitBodyPart::Chest },
		{ TEXT("spine_05"), EMVHitBodyPart::Chest },
		{ TEXT("clavicle_l"), EMVHitBodyPart::Chest },
		{ TEXT("clavicle_r"), EMVHitBodyPart::Chest },
		{ TEXT("pelvis"), EMVHitBodyPart::Gut },
		{ TEXT("spine_02"), EMVHitBodyPart::Gut },
		{ TEXT("spine_03"), EMVHitBodyPart::Gut },
		{ TEXT("upperarm_l"), EMVHitBodyPart::ArmL },
		{ TEXT("lowerarm_l"), EMVHitBodyPart::ArmL },
		{ TEXT("hand_l"), EMVHitBodyPart::ArmL },
		{ TEXT("upperarm_r"), EMVHitBodyPart::ArmR },
		{ TEXT("lowerarm_r"), EMVHitBodyPart::ArmR },
		{ TEXT("hand_r"), EMVHitBodyPart::ArmR },
		{ TEXT("thigh_l"), EMVHitBodyPart::LegL },
		{ TEXT("calf_l"), EMVHitBodyPart::LegL },
		{ TEXT("foot_l"), EMVHitBodyPart::LegL },
		{ TEXT("thigh_r"), EMVHitBodyPart::LegR },
		{ TEXT("calf_r"), EMVHitBodyPart::LegR },
		{ TEXT("foot_r"), EMVHitBodyPart::LegR },
	};

	// ...

	
}


// Called when the game starts
void UMVHitReaction::BeginPlay()
{
	Super::BeginPlay();

	// ...
	OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
	if (!OwnerCharacter)
	{
		UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(Construction): This Component's Owner is not AMVCharacterBase"));
	}
	StatComponent = GetOwner()->FindComponentByClass<UMVStatComponent>();
	if (!StatComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(Construction): Owner's Statcompoennt is null"));
	}
	ActionComponent = GetOwner()->FindComponentByClass<UMVActionComponent>();
	if (!ActionComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(Construction): Owner's ActionComponent is null"));
	}
	InputManagerComponent = GetOwner()->FindComponentByClass<UMVInputManagerComponent>();
	if(!InputManagerComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(Construction): Owner's InputManagerComponent is null"));
	}
	else
	{
		InputManagerComponent->RegisterActionInputHandler(this, MVActionInputHandlerPriorities::HitReaction);
	}

	if (StatComponent)
	{
		StatComponent->OnDead.AddUniqueDynamic(this, &UMVHitReaction::CancelGroggyAction);
	}
}

void UMVHitReaction::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	CancelGroggyAction();
	ClearHitSequence();
	if (StatComponent)
	{
		StatComponent->OnDead.RemoveDynamic(this, &UMVHitReaction::CancelGroggyAction);
	}
	if (InputManagerComponent)
	{
		InputManagerComponent->UnregisterActionInputHandler(this);
	}
	Super::EndPlay(EndPlayReason);
}

// Called every frame
void UMVHitReaction::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// ...
}

void UMVHitReaction::HandleHitEvent(const FMVResolvedHitData& HitData)
{
	if (!ActionComponent || !IsValid(HitReactionChooser))
	{
		return;
	}
	
	if (HitData.HitReactionType == EMVActionHitReactionType::None)
	{
		return;
	}

	// 죽었을 때 그냥 끝
	if (!StatComponent || StatComponent->IsDead())
	{
		return;
	}

	// Chooser Table에 사용할 Input 생성
	FMHitReactionChooserInput ChooserInput;
	FName HitBoneName = NAME_None;
	ChooserInput.HitReactionDir = CalculateHitDirection(HitData.HitDirection);
	ChooserInput.HitBodyPart = ResolveHitBodyPart(HitData.HitLocation, HitBoneName);
	ChooserInput.HitReactionType = HitData.HitReactionType;
	ChooserInput.bPoiseBreak = HitData.PoiseBreak;
	if (OwnerCharacter)
	{
		ChooserInput.bIsAir = OwnerCharacter->GetCharacterMovement()->IsFalling();
		ChooserInput.CurrentPosture = OwnerCharacter->GetCharacterIsLying() ? LyingPosture : EMVHitPosture::Standing;
	}
	ChooserInput.bIsGroggy = StatComponent->IsGroggy();
	UE_LOG(LogTemp, Log, TEXT("[HitReactionTrace] Frame=%llu Owner=%s Attacker=%s Type=%s Dir=%s Part=%s Bone=%s Posture=%s PoiseDamage=%.1f PoiseBreak=%d Air=%d Groggy=%d HitDirection=%s"),
		GFrameCounter, *GetNameSafe(GetOwner()), *GetNameSafe(HitData.Attacker.Get()),
		*UEnum::GetValueAsString(ChooserInput.HitReactionType), *UEnum::GetValueAsString(ChooserInput.HitReactionDir),
		*UEnum::GetValueAsString(ChooserInput.HitBodyPart), *HitBoneName.ToString(),
		*UEnum::GetValueAsString(ChooserInput.CurrentPosture), HitData.PoiseDamage, ChooserInput.bPoiseBreak,
		ChooserInput.bIsAir, ChooserInput.bIsGroggy, *HitData.HitDirection.ToCompactString());
	const bool bStartGroggy = ChooserInput.bIsGroggy && HitData.HitReactionType == EMVActionHitReactionType::Groggy;
	if (bStartGroggy && IsManagingGroggyAction(ActionComponent->GetActiveActionInstanceId())
		&& StatComponent->OnGroggyEnded.IsAlreadyBound(this, &UMVHitReaction::EndGroggySequence))
	{
		return;
	}
	
	// Chooser Table의 Context 생성 -> Chooser Table에서의 Input과 Output을 꽂아주는 것
	FChooserEvaluationContext ChooserContext;
	
	FDataTableRowHandle HitReactionRowHandle;
	FDataTableRowHandle GetupRowHandle;
	ChooserContext.AddStructParam(ChooserInput);
	ChooserContext.AddStructParam(HitReactionRowHandle);
	ChooserContext.AddStructParam(GetupRowHandle);

	// Chooser Table의 EvaluateChooser를 통해 나오는 결과 -> 현재는 ChooserTable의 결과는 FallBack느낌의 DataTable이다
	// 실제로 사용할 Output은 RowHandle이 될 것이고, RowHandle이 없는 경우에는 Fallback DataTable에 있는 Fallback Montage를 Additive Play해야함
	TSoftObjectPtr<UObject> SelectedObject;
	UChooserTable::EvaluateChooser(
		ChooserContext,
		HitReactionChooser,
		FObjectChooserBase::FObjectChooserSoftObjectIteratorCallback::CreateLambda
		(
			[&SelectedObject](const TSoftObjectPtr<UObject>& InResult)
			{
				SelectedObject = InResult;
				return FObjectChooserBase::EIteratorStatus::Stop;
			}
		)
	);

	// RowHandle이 없는 경우 -> 이 부분에서는 Fallback Montage로 Additive Play를 해야함
	if (HitReactionRowHandle.IsNull())
	{
		// Fallback Montage play
		UObject* ResolvedObject = SelectedObject.IsValid()
			? SelectedObject.Get()
			: SelectedObject.LoadSynchronous();
		UDataTable* SelectedDataTable = Cast<UDataTable>(ResolvedObject);
		if (!SelectedDataTable)
		{
			return;
		}
		FDataTableRowHandle FallbackRowHandle;
		FallbackRowHandle.DataTable = SelectedDataTable;
		FallbackRowHandle.RowName = FName(TEXT("Fallback"));
		ActionComponent->TryAdditiveFromRowHandle(FallbackRowHandle);
		return;
	}

	// HitReaction에 맞는 Getup RowHandle을 저장 -> 추후에 Getup Action을 Play할 때 사용
	// AdditiveCondition이 true인 경우에는 Getup RowHandle을 저장하지 않음 -> 가장 최근 HitReaction의 Getup RowHandle을 저장해야함
	if (bStartGroggy)
	{
		if (BeginGroggySequence(HitReactionRowHandle))
		{
			ApplyHitReactionLaunch(HitData.HitDirection, HitData.HitLaunchData);
		}
		return;
	}

	if (!ChooserInput.bIsGroggy && !GetupRowHandle.IsNull())
	{
		SelectedGetupRowHandle = GetupRowHandle;
	}


	// AdditiveCondition은 Additive Play를 해야하는 조건을 의미함
	const bool AdditiveCondition = ChooserInput.bIsAir || ChooserInput.bIsGroggy || !ChooserInput.bPoiseBreak;

	// RowHandle이 있는 경우 -> 이 부분에서는 RowHandle에 있는 Montage를 Play해야함
	// PoiseBreak이 true인 경우에는 후처리 추가	-> Action Rotate, Launch, 누움 시퀀스(row ResultPosture)
	if (!AdditiveCondition)
	{
		if (OwnerCharacter)
		{
			/*if (OwnerCharacter->IsInvincible())
			{
				return;
			}*/
			OwnerCharacter->SetCharacterIsLying(false);
		}

		// 후처리
		// Action Rotate
		AdjustActionRotation(ChooserInput, HitData.HitDirection, AdditiveCondition);

		// Launch Data가 있는 경우
		ApplyHitReactionLaunch(HitData.HitDirection, HitData.HitLaunchData);

		// 누울지는 선택된 row의 종료 자세가 정한다
		const EMVHitPosture ResultPosture = ResolveRowResultPosture(HitReactionRowHandle);
		if (ResultPosture != EMVHitPosture::Standing)
		{
			// 지상에서는 Land 섹션 시작, 공중에서는 착지 시점에 Land로 넘어가 누운 상태가 된다
			BeginHitSequence(HitData);
			LyingPosture = ResultPosture;
			// 회피 Chooser의 LyingFaceDirection은 밀려난 방향 기준이라 공격자 쪽의 반대 방향을 넘긴다
			EMVHitReactionDir PushedDir = EMVHitReactionDir::Back;
			switch (ChooserInput.HitReactionDir)
			{
			case EMVHitReactionDir::Back: PushedDir = EMVHitReactionDir::Front; break;
			case EMVHitReactionDir::Left: PushedDir = EMVHitReactionDir::Right; break;
			case EMVHitReactionDir::Right: PushedDir = EMVHitReactionDir::Left; break;
			default: break;
			}
			OwnerCharacter->SetLyingFaceDirection(PushedDir);
		}
	}
	
	// Hit Reaction Play (여기는 Additive일 수 도 있고 일반 Montage Play일 수도 있음)
	PlayHitReaction(HitReactionRowHandle, AdditiveCondition);
	

}

bool UMVHitReaction::TryHandleActionInput(FGameplayTag ActionInputTag, FVector2D ControllerSpaceInput, bool bHasMovementInput)
{
	// GetUp Action을 Play할 수 있는 Character의 조건
	if (!OwnerCharacter || OwnerCharacter->GetCharacterIsLying() == false || OwnerCharacter->bIsFalling == true)
	{
		return false;
	}

	// 땅에 닿은 후(EndHitSequence) 일정 시간이 지났는 지 확인 
	if(bCanGetUp == false)
	{
		return false;
	}

	if (ActionInputTag.IsValid() && !ActionInputTag.MatchesTagExact(MVGameplayTags::Action_Input_Dodge))
	{
		GetUpCharacter();
		return true;
	}

	return false;
}

EMVHitReactionDir UMVHitReaction::CalculateHitDirection(const FVector& HitDirection) const
{
	const AActor* OwnerActor = GetOwner();
	// HitDirection은 공격자 -> 피격자 방향이라 뒤집어서 공격자가 있는 쪽을 구한다
	const FVector AttackerSide = (-HitDirection).GetSafeNormal2D();
	if (!OwnerActor || AttackerSide.IsNearlyZero())
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitReactionTrace] Owner=%s HitDirection is zero. Front is used."), *GetNameSafe(OwnerActor));
		return EMVHitReactionDir::Front;
	}

	// 정면 0도, 오른쪽 +90도. -45 <= A < 45 Front, 45 <= A < 135 Right, -135 <= A < -45 Left, 나머지 Back
	const float ForwardDot = FVector::DotProduct(OwnerActor->GetActorForwardVector().GetSafeNormal2D(), AttackerSide);
	const float RightDot = FVector::DotProduct(OwnerActor->GetActorRightVector().GetSafeNormal2D(), AttackerSide);
	const float AngleDegrees = FMath::RadiansToDegrees(FMath::Atan2(RightDot, ForwardDot));
	if (AngleDegrees >= -45.0f && AngleDegrees < 45.0f)
	{
		return EMVHitReactionDir::Front;
	}
	if (AngleDegrees >= 45.0f && AngleDegrees < 135.0f)
	{
		return EMVHitReactionDir::Right;
	}
	if (AngleDegrees >= -135.0f && AngleDegrees < -45.0f)
	{
		return EMVHitReactionDir::Left;
	}
	return EMVHitReactionDir::Back;
}

EMVHitBodyPart UMVHitReaction::ResolveHitBodyPart(const FVector& HitLocation, FName& OutBoneName) const
{
	OutBoneName = NAME_None;
	const USkeletalMeshComponent* Mesh = OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
	if (!Mesh || HitLocation.IsNearlyZero())
	{
		return EMVHitBodyPart::Chest;
	}

	FClosestPointOnPhysicsAsset ClosestPoint;
	if (!Mesh->GetClosestPointOnPhysicsAsset(HitLocation, ClosestPoint, true))
	{
		return EMVHitBodyPart::Chest;
	}

	OutBoneName = ClosestPoint.BoneName;
	const EMVHitBodyPart* BodyPart = BoneBodyParts.Find(OutBoneName);
	return BodyPart ? *BodyPart : EMVHitBodyPart::Chest;
}

EMVHitPosture UMVHitReaction::ResolveRowResultPosture(const FDataTableRowHandle& RowHandle) const
{
	const UDataTable* Table = RowHandle.DataTable;
	const UScriptStruct* RowStruct = Table ? Table->GetRowStruct() : nullptr;
	if (!RowStruct || !RowStruct->IsChildOf(FMVHitReactionActionRow::StaticStruct()))
	{
		UE_LOG(LogTemp, Warning, TEXT("[HitReactionTrace] Row table %s is not FMVHitReactionActionRow. ResultPosture is unknown."),
			*GetNameSafe(Table));
		return EMVHitPosture::Standing;
	}

	const FMVHitReactionActionRow* Row = Table->FindRow<FMVHitReactionActionRow>(RowHandle.RowName, TEXT("HitReactionResultPosture"), false);
	return Row ? Row->ResultPosture : EMVHitPosture::Standing;
}

float UMVHitReaction::GetTimeUntilActiveSection(const FName SectionName) const
{
	const UAnimInstance* AnimInstance = OwnerCharacter && OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* Montage = ActionComponent ? ActionComponent->GetActiveActionMontage() : nullptr;
	const int32 SectionIndex = Montage ? Montage->GetSectionIndex(SectionName) : INDEX_NONE;
	if (!AnimInstance || SectionIndex == INDEX_NONE || !AnimInstance->Montage_IsPlaying(Montage))
	{
		return 0.0f;
	}

	float SectionStart = 0.0f;
	float SectionEnd = 0.0f;
	Montage->GetSectionStartAndEndTime(SectionIndex, SectionStart, SectionEnd);
	const float PlayRate = FMath::Max(KINDA_SMALL_NUMBER, FMath::Abs(AnimInstance->Montage_GetPlayRate(Montage)));
	return FMath::Max(0.0f, SectionStart - AnimInstance->Montage_GetPosition(Montage)) / PlayRate;
}

bool UMVHitReaction::PlayHitReaction(const FDataTableRowHandle& HitReactionRowHandle, bool AdditiveCondition)
{
	if (!ActionComponent)
	{
		return false;
	}
	
	if (AdditiveCondition)
	{
		ActionComponent->TryAdditiveFromRowHandle(HitReactionRowHandle);
	}
	else
	{
		ActionComponent->CancelActiveAction();
		ActionComponent->TryStartActionFromRowHandle(HitReactionRowHandle);
	}

	return true;
}

void UMVHitReaction::AdjustActionRotation(const FMHitReactionChooserInput& ChooserInput, const FVector& HitDirection, bool AdditiveCondition)
{
	const FVector AttackerSide = (-HitDirection).GetSafeNormal2D();
	if (AdditiveCondition || AttackerSide.IsNearlyZero() || !GetOwner())
	{
		return;
	}

	// 공격자가 판정 구역의 정중앙(Front 0, Right 90, Back 180, Left -90도)에 오도록 Yaw만 돌린다
	float SectionYaw = 0.0f;
	switch (ChooserInput.HitReactionDir)
	{
	case EMVHitReactionDir::Right: SectionYaw = 90.0f; break;
	case EMVHitReactionDir::Back: SectionYaw = 180.0f; break;
	case EMVHitReactionDir::Left: SectionYaw = -90.0f; break;
	default: break;
	}

	const float NewYaw = FRotator::NormalizeAxis(AttackerSide.Rotation().Yaw - SectionYaw);
	UE_LOG(LogTemp, Log, TEXT("[HitReactionTrace] Frame=%llu Owner=%s Rotate Dir=%s Yaw %.1f -> %.1f"),
		GFrameCounter, *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(ChooserInput.HitReactionDir),
		GetOwner()->GetActorRotation().Yaw, NewYaw);
	GetOwner()->SetActorRotation(FRotator(0.0f, NewYaw, 0.0f));
}

bool UMVHitReaction::ApplyHitReactionLaunch(const FVector& HitDirection, const FMVHitLaunchData& HitLaunchData)
{
	if (HitDirection.IsNearlyZero())
	{
		return false;
	}

	if (HitLaunchData.LaunchDuration < KINDA_SMALL_NUMBER &&
		HitLaunchData.LaunchDistance < KINDA_SMALL_NUMBER &&
		HitLaunchData.LaunchVerticalSpeed < KINDA_SMALL_NUMBER)
	{
		return false;
	}
	
	FVector NormalizedDirection = HitDirection.GetSafeNormal2D();
	
	const float LaunchDuration = FMath::Max(0.0f, HitLaunchData.LaunchDuration);
	const float HorizontalSpeed = LaunchDuration > KINDA_SMALL_NUMBER
		? FMath::Max(0.0f, HitLaunchData.LaunchDistance) / LaunchDuration
		: 0.0f;

	// HitDirection은 피격자 위치에서 공격자 위치를 뺀 월드 방향이다. Actor yaw가 바뀌어도 Launch 방향은 이 값 그대로 간다.
	FVector LaunchVelocity = NormalizedDirection * HorizontalSpeed;
	LaunchVelocity.Z = FMath::Max(0.0f, HitLaunchData.LaunchVerticalSpeed);

	if (!OwnerCharacter)
	{
		return false;
	}

	OwnerCharacter->LaunchCharacter(LaunchVelocity, true, false);

	return true;
}

bool UMVHitReaction::BeginHitSequence(const FMVResolvedHitData& HitData)
{
	if (!OwnerCharacter)
	{
		OwnerCharacter = Cast<AMVCharacterBase>(GetOwner());
		if (!OwnerCharacter)
		{
			UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(BeginHitSequence): This Component's Owner is Null"));
		}
	}
	if(!ActionComponent)
	{
		ActionComponent = GetOwner()->FindComponentByClass<UMVActionComponent>();
		if (!ActionComponent)
		{
			UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(BeginHitSequence): Owner's ActionComponent is Null"));
		}
	}
	if(!InputManagerComponent)
	{
		InputManagerComponent = GetOwner()->FindComponentByClass<UMVInputManagerComponent>();
		if(!InputManagerComponent)
		{
			UE_LOG(LogTemp, Warning, TEXT("MVHitRreaction(BeginHitSequence): Owner's InputManagerComponent is Null"));
		}
	}

	if(HitSequenceTimerHandle.IsValid() || GetUpTimerHandle.IsValid())
	{
		GetWorld()->GetTimerManager().ClearTimer(HitSequenceTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(GetUpTimerHandle);
		GetWorld()->GetTimerManager().ClearTimer(AutoGetUpTimerHandle);
		OwnerCharacter->MovementModeChangedDelegate.RemoveDynamic(this, &UMVHitReaction::OwnerCharacterLandEvent);
		OwnerCharacter->OnChangedCharacterIsLying.RemoveDynamic(this, &UMVHitReaction::UnbindCharacterMovementEvent);
	}
	// 일정 시간 이후 GetUpCharacter 할 수 있는 상태로 변경 -> 이 상태는 다시 맞을 시 비활성화 해야함
	bCanGetUp = false;

	GetWorld()->GetTimerManager().SetTimer(
		HitSequenceTimerHandle,
		FTimerDelegate::CreateLambda(
			[this, HitData]()
			{
				if(OwnerCharacter->GetCharacterMovement()->IsFalling())
				{
					// 바닥 탐지 시작 (이벤트 바인드)
					OwnerCharacter->MovementModeChangedDelegate.AddUniqueDynamic(this, &UMVHitReaction::OwnerCharacterLandEvent);
					OwnerCharacter->OnChangedCharacterIsLying.AddUniqueDynamic(this, &UMVHitReaction::UnbindCharacterMovementEvent);
					return;
				}

				// 지상에서는 넘어지는 동작이 끝나 Land 섹션에 닿을 때 누운 상태가 된다
				const float TimeUntilLand = GetTimeUntilActiveSection(HitSequenceLandSectionName);
				if (TimeUntilLand > KINDA_SMALL_NUMBER)
				{
					GetWorld()->GetTimerManager().SetTimer(HitSequenceTimerHandle, this, &UMVHitReaction::EndHitSequence, TimeUntilLand, false);
					return;
				}
				EndHitSequence();
			}),
		0.5f,
		false);

	OwnerCharacter->SetCharacterMovementRotationActive(false, false);
	bHitSequenceMovementRestricted = true;

	return true;
}

bool UMVHitReaction::BeginGroggySequence(const FDataTableRowHandle& RowHandle)
{
	if (!OwnerCharacter || !StartGroggyAction(RowHandle))
	{
		UE_LOG(LogTemp, Warning, TEXT("Groggy reaction did not start. Owner=%s Row=%s"),
			*GetNameSafe(GetOwner()), *RowHandle.RowName.ToString());
		return false;
	}

	ClearHitSequence();
	OwnerCharacter->SetCharacterIsLying(false);
	StatComponent->OnGroggyEnded.AddUniqueDynamic(this, &UMVHitReaction::EndGroggySequence);
	ActionComponent->OnActionEnded.AddUniqueDynamic(this, &UMVHitReaction::HandleGroggyActionEnded);
	ActionComponent->OnActiveActionReplacementFinished.AddUObject(this, &UMVHitReaction::HandleGroggyActionReplacementFinished);
	return true;
}

bool UMVHitReaction::StartGroggyAction(const FDataTableRowHandle& RowHandle, const FName StartSection)
{
	const bool bStarted = ActionComponent->TryTransitionActionFromRowHandle(
		RowHandle, StartSection, 0.1f, EMVActionDomain::HitReaction);
	const int32 ActiveId = ActionComponent->GetActiveActionInstanceId();
	if (!bStarted || ActiveId == INDEX_NONE || ActionComponent->GetActiveActionRowName() != RowHandle.RowName)
	{
		return false;
	}

	GroggyActionInstanceId = ActiveId;
	GroggyRowHandle = RowHandle;
	ActionComponent->SetActiveActionLocomotionRestricted(ActiveId, true);
	return true;
}

bool UMVHitReaction::IsManagingGroggyAction(const int32 ActionInstanceId) const
{
	return GroggyActionInstanceId != INDEX_NONE && GroggyActionInstanceId == ActionInstanceId;
}

void UMVHitReaction::ClearHitSequence()
{
	if (OwnerCharacter)
	{
		UnbindCharacterMovementEvent(false);
	}
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HitSequenceTimerHandle);
		World->GetTimerManager().ClearTimer(GetUpTimerHandle);
		World->GetTimerManager().ClearTimer(AutoGetUpTimerHandle);
	}
	if (bHitSequenceMovementRestricted && OwnerCharacter)
	{
		OwnerCharacter->SetCharacterMovementRotationActive(true, true);
	}
	bHitSequenceMovementRestricted = false;
	bCanGetUp = false;
	SelectedGetupRowHandle = FDataTableRowHandle();
}

void UMVHitReaction::OwnerCharacterLandEvent(ACharacter* Character, EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{

	// 다시 떨어질 때는 떨어지는 Montage로 이동
	if (OwnerCharacter->GetCharacterMovement()->IsFalling())
	{
		bool JumpResult = ActionComponent->TryJumpActiveActionSection(HitSequenceFallSectionName);
		if (!JumpResult)
		{
			ActionComponent->CancelActiveAction();
		}
		if(GetUpTimerHandle.IsValid())
		{
			GetWorld()->GetTimerManager().ClearTimer(GetUpTimerHandle);
		}
		GetWorld()->GetTimerManager().ClearTimer(AutoGetUpTimerHandle);
		bCanGetUp = false;
		return;
	}

	EndHitSequence();
}

void UMVHitReaction::EndHitSequence()
{
	if (HitSequenceTimerHandle.IsValid())
	{
		GetWorld()->GetTimerManager().ClearTimer(HitSequenceTimerHandle);
	}

	// Jump to Land section
	if (!ActionComponent)
	{
		return;
	}
	
	// Secton Jump 실행. Intro가 다음 섹션으로 이미 Land에 들어갔으면 다시 시작하지 않는다
	const UAnimInstance* AnimInstance = OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr;
	const UAnimMontage* ActiveMontage = ActionComponent->GetActiveActionMontage();
	const bool bAlreadyLanded = AnimInstance && ActiveMontage
		&& AnimInstance->Montage_GetCurrentSection(ActiveMontage) == HitSequenceLandSectionName;
	if (!bAlreadyLanded && !ActionComponent->TryJumpActiveActionSection(HitSequenceLandSectionName))
	{
		ActionComponent->CancelActiveAction();
	}
	OwnerCharacter->SetCharacterIsLying(true);

	// 일정 시간 이후 GetUpCharacter 할 수 있는 상태로 변경 -> 이 상태는 다시 맞을 시 비활성화 해야함
	GetWorld()->GetTimerManager().SetTimer(
		GetUpTimerHandle,
		FTimerDelegate::CreateLambda(
			[this]()
			{
				bCanGetUp = true;
			}),
		CanGetupDelay,
		false);

	LoopLyingSection();
	if (AutoGetupDelay > 0.0f)
	{
		GetWorld()->GetTimerManager().SetTimer(
			AutoGetUpTimerHandle,
			FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (OwnerCharacter && OwnerCharacter->GetCharacterIsLying() && !OwnerCharacter->GetCharacterMovement()->IsFalling())
				{
					UE_LOG(LogTemp, Log, TEXT("[LyingTrace] F=%llu AutoGetup"), GFrameCounter);
					GetUpCharacter();
				}
			}),
			AutoGetupDelay,
			false);
	}

	// 넘어지는 중 눌러 둔 회피 등 행동 입력을 누운 순간 다시 보낸다
	const bool bReplayed = InputManagerComponent && InputManagerComponent->TryReplayBufferedActionInput();
	UE_LOG(LogTemp, Log, TEXT("[LyingTrace] F=%llu Landed BufferedReplay=%d AutoGetupDelay=%.2f"), GFrameCounter, bReplayed ? 1 : 0, AutoGetupDelay);
}

void UMVHitReaction::LoopLyingSection()
{
	UAnimInstance* AnimInstance = OwnerCharacter && OwnerCharacter->GetMesh() ? OwnerCharacter->GetMesh()->GetAnimInstance() : nullptr;
	UAnimMontage* ActiveMontage = ActionComponent ? ActionComponent->GetActiveActionMontage() : nullptr;
	if (!AnimInstance || !ActiveMontage || ActiveMontage->CompositeSections.IsEmpty())
	{
		return;
	}
	const FName LastSection = ActiveMontage->CompositeSections.Last().SectionName;
	AnimInstance->Montage_SetNextSection(LastSection, LastSection, ActiveMontage);
}

void UMVHitReaction::GetUpCharacter()
{
	GetWorld()->GetTimerManager().ClearTimer(AutoGetUpTimerHandle);
	// BlockMovementInput 해제
	OwnerCharacter->SetCharacterMovementRotationActive(true, true);
	bHitSequenceMovementRestricted = false;

	// 다른 입력 시 Getup 실행
	// 누운 몽타주를 먼저 멈추면 블렌드 사이에 로코모션이 섞여 튀므로 같은 슬롯에서 바로 교차 블렌드한다
	UAnimMontage* LyingMontage = ActionComponent->GetActiveActionMontage();
	const bool bGetupStarted = ActionComponent->TryTransitionActionFromRowHandle(SelectedGetupRowHandle);
	UAnimMontage* GetupMontage = ActionComponent->GetActiveActionMontage();
	UE_LOG(LogTemp, Log, TEXT("[LyingTrace] F=%llu GetUp Started=%d From=%s To=%s FromGroup=%s ToGroup=%s BlendIn=%.2f"),
		GFrameCounter, bGetupStarted ? 1 : 0, *GetNameSafe(LyingMontage), *GetNameSafe(GetupMontage),
		LyingMontage ? *LyingMontage->GetGroupName().ToString() : TEXT("-"),
		GetupMontage ? *GetupMontage->GetGroupName().ToString() : TEXT("-"),
		GetupMontage ? GetupMontage->BlendIn.GetBlendTime() : -1.0f);

	OwnerCharacter->SetCharacterIsLying(false);
	LyingPosture = EMVHitPosture::Standing;
}

void UMVHitReaction::UnbindCharacterMovementEvent(bool bNewState)
{
	if(bNewState == false)
	{
		OwnerCharacter->MovementModeChangedDelegate.RemoveDynamic(this, &UMVHitReaction::OwnerCharacterLandEvent);
		OwnerCharacter->OnChangedCharacterIsLying.RemoveDynamic(this, &UMVHitReaction::UnbindCharacterMovementEvent);
	}
}

void UMVHitReaction::EndGroggySequence()
{
	StatComponent->OnGroggyEnded.RemoveDynamic(this, &UMVHitReaction::EndGroggySequence);
	const int32 ActiveId = ActionComponent->GetActiveActionInstanceId();
	if (!IsManagingGroggyAction(ActiveId))
	{
		ClearGroggySequence();
		return;
	}
	if (StatComponent->IsDead())
	{
		CancelGroggyAction();
		return;
	}

	ActionComponent->SetActiveActionLocomotionRestricted(ActiveId, false);
	if (!ActionComponent->TryJumpActiveActionSection(GroggySequenceEndSectionName))
	{
		ClearGroggySequence();
		ActionComponent->CancelActiveAction();
	}
}

void UMVHitReaction::HandleGroggyActionEnded(FName, FName, bool)
{
	const int32 ActiveId = ActionComponent->GetActiveActionInstanceId();
	if (!ActionComponent->IsActionReplacementInProgress(GroggyActionInstanceId) && !IsManagingGroggyAction(ActiveId))
	{
		ClearGroggySequence();
	}
}

void UMVHitReaction::HandleGroggyActionReplacementFinished(
	const int32 PreviousActionId, const FName PreviousSection, const bool bStarted)
{
	if (!IsManagingGroggyAction(PreviousActionId))
	{
		return;
	}

	if (bStarted)
	{
		ClearGroggySequence();
		return;
	}

	if (ActionComponent->GetActiveActionInstanceId() == PreviousActionId)
	{
		return;
	}

	const FDataTableRowHandle PreviousGroggyRow = GroggyRowHandle;
	if (ActionComponent->IsActionRunning() || StatComponent->IsDead() || !StatComponent->IsGroggy()
		|| !StartGroggyAction(PreviousGroggyRow, PreviousSection))
	{
		ClearGroggySequence();
	}
}

void UMVHitReaction::CancelGroggyAction()
{
	const bool bGroggyActionActive = ActionComponent && IsManagingGroggyAction(ActionComponent->GetActiveActionInstanceId());
	ClearGroggySequence();
	if (bGroggyActionActive)
	{
		ActionComponent->CancelActiveAction();
	}
}

void UMVHitReaction::ClearGroggySequence()
{
	if (StatComponent)
	{
		StatComponent->OnGroggyEnded.RemoveDynamic(this, &UMVHitReaction::EndGroggySequence);
	}
	if (ActionComponent)
	{
		ActionComponent->OnActionEnded.RemoveDynamic(this, &UMVHitReaction::HandleGroggyActionEnded);
		ActionComponent->OnActiveActionReplacementFinished.RemoveAll(this);
	}
	GroggyActionInstanceId = INDEX_NONE;
	GroggyRowHandle = FDataTableRowHandle();
}

