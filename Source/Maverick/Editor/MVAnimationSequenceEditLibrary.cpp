#include "Editor/MVAnimationSequenceEditLibrary.h"

#include "Animation/AnimSequence.h"
#if WITH_EDITOR
#include "Animation/AnimData/IAnimationDataController.h"
#endif

bool UMVAnimationSequenceEditLibrary::FinalizeAnimationFrameRate(UAnimSequence* Sequence)
{
#if WITH_EDITOR
	if (Sequence && GIsEditor && !IsRunningGame())
	{
		Sequence->GetController().NotifyPopulated();
		return true;
	}
#endif
	return false;
}
