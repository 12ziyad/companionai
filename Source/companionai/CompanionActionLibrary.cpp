#include "CompanionActionLibrary.h"
#include "Animation/AnimSequenceBase.h"

const UAnimSequenceBase* UCompanionActionLibrary::PickAnimByTag(FName Tag) const
{
	TArray<const FCompanionActionDef*> Matches;
	float TotalWeight = 0.0f;

	for (const FCompanionActionDef& A : Actions)
	{
		if (A.Tag == Tag && A.Anim)
		{
			Matches.Add(&A);
			TotalWeight += FMath::Max(0.0f, A.Weight);
		}
	}

	if (Matches.Num() == 0 || TotalWeight <= 0.0f)
	{
		return nullptr;
	}

	float R = FMath::FRandRange(0.0f, TotalWeight);
	for (const FCompanionActionDef* M : Matches)
	{
		R -= FMath::Max(0.0f, M->Weight);
		if (R <= 0.0f)
		{
			return M->Anim;
		}
	}

	return Matches.Last()->Anim;
}
