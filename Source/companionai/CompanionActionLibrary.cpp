#include "CompanionActionLibrary.h"
#include "Animation/AnimSequenceBase.h"

const UAnimSequenceBase* UCompanionActionLibrary::PickAnimByTag(FName Tag) const
{
	TArray<const FCompanionActionDef*> Matches;
	float Total = 0.0f;

	for (const FCompanionActionDef& A : Actions)
	{
		if (A.Tag == Tag && A.Anim)
		{
			Matches.Add(&A);
			Total += FMath::Max(0.001f, A.Weight);
		}
	}

	if (Matches.Num() == 0 || Total <= 0.0f) return nullptr;

	float R = FMath::FRand() * Total;
	for (const FCompanionActionDef* M : Matches)
	{
		R -= FMath::Max(0.001f, M->Weight);
		if (R <= 0.0f) return M->Anim;
	}

	return Matches.Last()->Anim;
}

bool UCompanionActionLibrary::GetCandidatesByTag(
	FName Tag,
	TArray<const FCompanionActionDef*>& OutDefs
) const
{
	OutDefs.Reset();

	for (const FCompanionActionDef& A : Actions)
	{
		if (A.Tag == Tag && A.Anim)
		{
			OutDefs.Add(&A);
		}
	}

	return OutDefs.Num() > 0;
}

FString UCompanionActionLibrary::BuildActionCatalogText(int32 MaxChars) const
{
	FString Out;
	Out += TEXT("AVAILABLE_ACTIONS (choose ONE tag or None):\n");

	for (const FCompanionActionDef& A : Actions)
	{
		if (A.Tag.IsNone() || !A.Anim) continue;

		Out += FString::Printf(TEXT("- Tag: %s\n"), *A.Tag.ToString());
		Out += FString::Printf(TEXT("  Description: %s\n"), A.Description.IsEmpty() ? TEXT("(none)") : *A.Description);
		Out += FString::Printf(TEXT("  UseCases: %s\n"), A.UseCases.IsEmpty() ? TEXT("(none)") : *A.UseCases);
		Out += FString::Printf(TEXT("  AvoidWhen: %s\n"), A.AvoidWhen.IsEmpty() ? TEXT("(none)") : *A.AvoidWhen);
		Out += FString::Printf(TEXT("  Energy: %s\n"), A.EnergyLevel.IsEmpty() ? TEXT("(none)") : *A.EnergyLevel);
		Out += FString::Printf(TEXT("  CooldownSeconds: %.2f\n"), A.CooldownSeconds);
		Out += FString::Printf(TEXT("  Reusable: %s\n"), A.bReusable ? TEXT("true") : TEXT("false"));
		Out += TEXT("\n");

		if (MaxChars > 0 && Out.Len() > MaxChars)
		{
			Out.LeftInline(MaxChars);
			Out += TEXT("\n(TRUNCATED)\n");
			break;
		}
	}

	return Out;
}
