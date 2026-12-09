#include "AI/Condition/MVHitReactionEnterCondition.h"

#include "AIController.h"
#include "Character/MVCharacterBase.h"
#include "Components/MVHitReaction.h"
#include "StateTreeExecutionContext.h"

namespace
{
APawn* HitReactionEnterResolveOwner(FStateTreeExecutionContext& Context, const TObjectPtr<APawn>& BoundOwner)
{
	if (BoundOwner)
	{
		return BoundOwner;
	}

	if (const AAIController* AIController = Cast<AAIController>(Context.GetOwner()))
	{
		return AIController->GetPawn();
	}

	return Cast<APawn>(Context.GetOwner());
}

bool HitReactionEnterIsStateTreeHandledType(const EMVActionHitReactionType HitReactionType)
{
	switch (HitReactionType)
	{
	case EMVActionHitReactionType::Medium:
	case EMVActionHitReactionType::Heavy:
	case EMVActionHitReactionType::Stagger:
	case EMVActionHitReactionType::Stumble:
	case EMVActionHitReactionType::KnockDown:
	case EMVActionHitReactionType::Slamdown:
	case EMVActionHitReactionType::Trip:
	case EMVActionHitReactionType::Airborne:
	case EMVActionHitReactionType::Groggy:
		return true;
	case EMVActionHitReactionType::None:
	default:
		return false;
	}
}

bool HitReactionEnterMatchesTypeFilter(
	const EMVActionHitReactionType HitReactionType,
	const EMVHitReactionEnterTypeFilter TypeFilter)
{
	switch (TypeFilter)
	{
	case EMVHitReactionEnterTypeFilter::GroggyOnly:
		return HitReactionType == EMVActionHitReactionType::Groggy;
	case EMVHitReactionEnterTypeFilter::Any:
		return true;
	case EMVHitReactionEnterTypeFilter::NonGroggy:
	default:
		return HitReactionType != EMVActionHitReactionType::Groggy;
	}
}
}

bool FMVHitReactionEnterCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData<FInstanceDataType>(*this);

	if (InstanceData.bRequireHitReactionType
		&& InstanceData.HitData.HitReactionType == EMVActionHitReactionType::None)
	{
		return false;
	}

	if (InstanceData.bRequireStateTreeHandledHitReactionType
		&& !HitReactionEnterIsStateTreeHandledType(InstanceData.HitData.HitReactionType))
	{
		return false;
	}

	if (!HitReactionEnterMatchesTypeFilter(
		InstanceData.HitData.HitReactionType,
		InstanceData.HitReactionTypeFilter))
	{
		return false;
	}

	APawn* Owner = HitReactionEnterResolveOwner(Context, InstanceData.Owner);
	if (!Owner)
	{
		return false;
	}

	if (InstanceData.bRequireOwnerAsVictim && InstanceData.HitData.Victim.Get() != Cast<AMVCharacterBase>(Owner))
	{
		return false;
	}

	if (InstanceData.bRequireHitReactionComponent
		&& !Owner->FindComponentByClass<UMVHitReaction>())
	{
		return false;
	}

	return true;
}
