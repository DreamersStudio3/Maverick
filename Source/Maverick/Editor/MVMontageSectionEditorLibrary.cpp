#include "Editor/MVMontageSectionEditorLibrary.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"

TArray<FString> UMVMontageSectionEditorLibrary::DescribeMontageSections(const UAnimMontage* Montage)
{
	TArray<FString> Result;
	if (!Montage)
	{
		return Result;
	}
	for (const FCompositeSection& Section : Montage->CompositeSections)
	{
		Result.Add(FString::Printf(TEXT("%s@%.3f->%s"), *Section.SectionName.ToString(), Section.GetTime(), *Section.NextSectionName.ToString()));
	}
	return Result;
}

bool UMVMontageSectionEditorLibrary::SetMontageSection(UAnimMontage* Montage, FName SectionName, float StartTime, FName NextSectionName)
{
#if WITH_EDITOR
	if (!Montage || SectionName.IsNone() || StartTime < 0.0f || StartTime > Montage->GetPlayLength())
	{
		return false;
	}

	int32 Index = Montage->GetSectionIndex(SectionName);
	if (Index == INDEX_NONE)
	{
		Index = Montage->AddAnimCompositeSection(SectionName, StartTime);
		if (Index == INDEX_NONE)
		{
			return false;
		}
	}

	Montage->Modify();
	FCompositeSection& Section = Montage->CompositeSections[Index];
	Section.Link(Montage, StartTime);
	Section.NextSectionName = NextSectionName;
	Montage->CompositeSections.Sort([](const FCompositeSection& A, const FCompositeSection& B)
	{
		return A.GetTime() < B.GetTime();
	});
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}

TArray<FString> UMVMontageSectionEditorLibrary::DescribeMontageNotifyStates(const UAnimMontage* Montage)
{
	TArray<FString> Result;
	if (!Montage)
	{
		return Result;
	}
	for (int32 Index = 0; Index < Montage->Notifies.Num(); ++Index)
	{
		const FAnimNotifyEvent& Event = Montage->Notifies[Index];
		if (Event.NotifyStateClass)
		{
			Result.Add(FString::Printf(TEXT("%d:%s@%.3f+%.3f"), Index, *Event.NotifyStateClass->GetClass()->GetName(), Event.GetTriggerTime(), Event.GetDuration()));
		}
	}
	return Result;
}

bool UMVMontageSectionEditorLibrary::SetMontageNotifyStateRange(UAnimMontage* Montage, int32 NotifyIndex, float StartTime, float Duration)
{
#if WITH_EDITOR
	if (!Montage || !Montage->Notifies.IsValidIndex(NotifyIndex) || !Montage->Notifies[NotifyIndex].NotifyStateClass
		|| StartTime < 0.0f || Duration <= 0.0f || StartTime + Duration > Montage->GetPlayLength() + KINDA_SMALL_NUMBER)
	{
		return false;
	}

	Montage->Modify();
	FAnimNotifyEvent& Event = Montage->Notifies[NotifyIndex];
	Event.Link(Montage, StartTime);
	Event.TriggerTimeOffset = GetTriggerTimeOffsetForType(Montage->CalculateOffsetForNotify(StartTime));
	Event.SetDuration(Duration);
	Event.EndLink.Link(Montage, StartTime + Duration);
	Event.EndTriggerTimeOffset = GetTriggerTimeOffsetForType(Montage->CalculateOffsetForNotify(StartTime + Duration));
	Montage->RefreshCacheData();
	Montage->PostEditChange();
	Montage->MarkPackageDirty();
	return true;
#else
	return false;
#endif
}
