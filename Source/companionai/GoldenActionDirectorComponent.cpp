#include "GoldenActionDirectorComponent.h"

#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimMontage.h"

UGoldenActionDirectorComponent::UGoldenActionDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UGoldenActionDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheMeshAndAnim();
}

void UGoldenActionDirectorComponent::ClearRequestedActions()
{
	// We don't keep a queue; we just clear anti-spam memory
	LastDisplayText.Empty();
	DebugPrint(TEXT("ClearRequestedActions()"));
}

void UGoldenActionDirectorComponent::RequestActionsFromAI(const FAIIntentEnvelope& Env)
{
	CacheMeshAndAnim();

	if (!CachedAnimInstance)
	{
		DebugPrint(TEXT("RequestActionsFromAI: Missing AnimInstance"));
		return;
	}

	if (!ActionLibrary)
	{
		DebugPrint(TEXT("RequestActionsFromAI: Missing ActionLibrary (assign it in Details panel)"));
		return;
	}

	// ✅ Anti-spam: same exact reply text shouldn't replay animations
	if (!Env.DisplayText.IsEmpty() && Env.DisplayText == LastDisplayText)
	{
		DebugPrint(TEXT("RequestActionsFromAI: same DisplayText again -> skip anim"));
		return;
	}
	LastDisplayText = Env.DisplayText;

	// ✅ Intensity threshold
	if (Env.Intensity < MinIntensityToPlay)
	{
		DebugPrint(FString::Printf(TEXT("RequestActionsFromAI: intensity %.2f < %.2f -> skip anim"),
			Env.Intensity, MinIntensityToPlay));
		return;
	}

	const FName Tag = ChooseTagFromEnvelope(Env);
	if (Tag.IsNone())
	{
		DebugPrint(TEXT("RequestActionsFromAI: no tag chosen (text-only)"));
		return;
	}

	TryPlayTag(Tag);
}

FName UGoldenActionDirectorComponent::ChooseTagFromEnvelope(const FAIIntentEnvelope& Env) const
{
	// ✅ 1) Respect explicit actions FIRST if strong enough
	float BestStrength = 0.f;
	FName BestTag = NAME_None;

	for (const FAIActionCommand& Cmd : Env.Actions)
	{
		if (Cmd.Tag.IsNone()) continue;

		const float Strength = FMath::Clamp(Cmd.Strength, 0.f, 1.f);
		if (Strength > BestStrength)
		{
			BestStrength = Strength;
			BestTag = Cmd.Tag;
		}
	}

	if (!BestTag.IsNone() && BestStrength >= MinActionStrengthToPlay)
	{
		// ✅ Whitelist only (prevents “wave for everything”)
		if (BestTag == FName(TEXT("WaveSmall")) || BestTag == FName(TEXT("Laugh")))
		{
			return BestTag;
		}
	}

	// ✅ 2) Otherwise map from intent/emotion (STRICT)
	// Wave ONLY for greet
	if (Env.Intent == ECompanionIntent::Greet)
	{
		if (FMath::FRand() <= GreetChance)
			return FName(TEXT("WaveSmall"));
		return NAME_None;
	}

	// Laugh ONLY for funny/playful vibe
	const bool bFunnyIntent = (Env.Intent == ECompanionIntent::Funny);
	const bool bPlayfulEmotion =
		(Env.Emotion == ECompanionEmotion::Happy) ||
		(Env.Emotion == ECompanionEmotion::Playful);

	if (bFunnyIntent || bPlayfulEmotion)
	{
		if (FMath::FRand() <= LaughChance)
			return FName(TEXT("Laugh"));
		return NAME_None;
	}

	return NAME_None;
}

void UGoldenActionDirectorComponent::TryPlayTag(FName Tag)
{
	if (!ActionLibrary || !CachedAnimInstance || !CachedMesh)
	{
		DebugPrint(TEXT("TryPlayTag: Missing requirements"));
		return;
	}

	// Choose cooldown by tag
	float CooldownToUse = 0.f;
	if (Tag == FName(TEXT("WaveSmall"))) CooldownToUse = GreetCooldownSeconds;
	if (Tag == FName(TEXT("Laugh")))     CooldownToUse = LaughCooldownSeconds;

	if (!IsAllowedByCooldown(Tag, CooldownToUse))
	{
		DebugPrint(FString::Printf(TEXT("TryPlayTag: '%s' blocked by cooldown"), *Tag.ToString()));
		return;
	}

	// Resolve animations from ActionLibrary.Actions
	TArray<UObject*> AnimObjs;
	TArray<float> Weights;
	TArray<float> Cooldowns;

	if (!ResolveActionsForTag(Tag, AnimObjs, Weights, Cooldowns) || AnimObjs.Num() == 0)
	{
		DebugPrint(FString::Printf(TEXT("TryPlayTag: Tag '%s' not found in ActionLibrary.Actions"), *Tag.ToString()));
		return;
	}

	// Weighted random pick
	float TotalWeight = 0.f;
	for (float W : Weights) TotalWeight += FMath::Max(0.001f, W);

	float Pick = FMath::FRand() * TotalWeight;
	int32 Index = 0;

	for (int32 i = 0; i < Weights.Num(); i++)
	{
		Pick -= FMath::Max(0.001f, Weights[i]);
		if (Pick <= 0.f) { Index = i; break; }
	}

	UObject* AnimObj = AnimObjs.IsValidIndex(Index) ? AnimObjs[Index] : nullptr;
	if (!AnimObj)
	{
		DebugPrint(TEXT("TryPlayTag: AnimObj null"));
		return;
	}

	// Override cooldown if action row has one
	if (Cooldowns.IsValidIndex(Index) && Cooldowns[Index] > 0.f)
	{
		CooldownToUse = Cooldowns[Index];
	}

	// Play Montage directly
	if (UAnimMontage* Montage = Cast<UAnimMontage>(AnimObj))
	{
		DebugPrint(FString::Printf(TEXT("Play Montage: %s"), *Montage->GetName()));
		CachedAnimInstance->Montage_Play(Montage, OneShotPlayRate);
		SetCooldown(Tag, CooldownToUse);
		return;
	}

	// Play Sequence through Slot as Dynamic Montage
	if (UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(AnimObj))
	{
		DebugPrint(FString::Printf(TEXT("Play Seq (Slot=%s): %s"), *SlotName.ToString(), *Seq->GetName()));

		UAnimMontage* Dyn = CachedAnimInstance->PlaySlotAnimationAsDynamicMontage(
			Seq,
			SlotName,
			OneShotBlendIn,
			OneShotBlendOut,
			OneShotPlayRate,
			OneShotLoopCount
		);

		if (Dyn)
		{
			SetCooldown(Tag, CooldownToUse);
		}
		else
		{
			DebugPrint(TEXT("TryPlayTag: Dynamic montage failed (Slot mismatch or AnimBP slot missing?)"));
		}

		return;
	}

	DebugPrint(TEXT("TryPlayTag: Anim is not Montage or AnimSequenceBase"));
}

void UGoldenActionDirectorComponent::CacheMeshAndAnim()
{
	if (CachedMesh && CachedAnimInstance) return;

	AActor* Owner = GetOwner();
	if (!Owner) return;

	CachedMesh = Owner->FindComponentByClass<USkeletalMeshComponent>();
	if (!CachedMesh)
	{
		DebugPrint(TEXT("CacheMeshAndAnim: No SkeletalMeshComponent found"));
		return;
	}

	CachedAnimInstance = CachedMesh->GetAnimInstance();
	if (!CachedAnimInstance)
	{
		DebugPrint(TEXT("CacheMeshAndAnim: No AnimInstance found"));
	}
}

bool UGoldenActionDirectorComponent::IsAllowedByCooldown(FName Tag, float CooldownSeconds) const
{
	if (CooldownSeconds <= 0.f) return true;

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	if (const float* NextAllowed = TagNextAllowedTime.Find(Tag))
	{
		return Now >= *NextAllowed;
	}
	return true;
}

void UGoldenActionDirectorComponent::SetCooldown(FName Tag, float CooldownSeconds)
{
	if (CooldownSeconds <= 0.f) return;

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;
	TagNextAllowedTime.Add(Tag, Now + CooldownSeconds);
}

// -----------------------------
// Read ActionLibrary.Actions safely via reflection
// -----------------------------
bool UGoldenActionDirectorComponent::ResolveActionsForTag(
	FName DesiredTag,
	TArray<UObject*>& OutAnimObjs,
	TArray<float>& OutWeights,
	TArray<float>& OutCooldowns
) const
{
	OutAnimObjs.Reset();
	OutWeights.Reset();
	OutCooldowns.Reset();

	if (!ActionLibrary) return false;

	FProperty* ActionsProp = ActionLibrary->GetClass()->FindPropertyByName(TEXT("Actions"));
	FArrayProperty* ArrayProp = CastField<FArrayProperty>(ActionsProp);
	if (!ArrayProp) return false;

	FStructProperty* StructInner = CastField<FStructProperty>(ArrayProp->Inner);
	if (!StructInner) return false;

	FScriptArrayHelper Helper(ArrayProp, ArrayProp->ContainerPtrToValuePtr<void>(ActionLibrary));

	for (int32 i = 0; i < Helper.Num(); i++)
	{
		uint8* ElemPtr = Helper.GetRawPtr(i);
		if (!ElemPtr) continue;

		// Tag field
		FProperty* TagProp = StructInner->Struct->FindPropertyByName(TEXT("Tag"));
		if (!TagProp) TagProp = StructInner->Struct->FindPropertyByName(TEXT("tag"));
		if (!TagProp) continue;

		FName TagValue = NAME_None;
		if (FNameProperty* NameProp = CastField<FNameProperty>(TagProp))
		{
			TagValue = NameProp->GetPropertyValue_InContainer(ElemPtr);
		}

		if (TagValue != DesiredTag) continue;

		// Anim field
		UObject* AnimObj = nullptr;
		if (FProperty* AnimProp = StructInner->Struct->FindPropertyByName(TEXT("Anim")))
		{
			if (FObjectProperty* ObjProp = CastField<FObjectProperty>(AnimProp))
			{
				AnimObj = ObjProp->GetObjectPropertyValue_InContainer(ElemPtr);
			}
		}

		// Weight field
		float Weight = 1.f;
		if (FProperty* WeightProp = StructInner->Struct->FindPropertyByName(TEXT("Weight")))
		{
			if (FFloatProperty* FloatProp = CastField<FFloatProperty>(WeightProp))
			{
				Weight = FloatProp->GetPropertyValue_InContainer(ElemPtr);
			}
		}

		// CooldownSeconds field
		float Cooldown = 0.f;
		if (FProperty* CDProp = StructInner->Struct->FindPropertyByName(TEXT("CooldownSeconds")))
		{
			if (FFloatProperty* FloatProp = CastField<FFloatProperty>(CDProp))
			{
				Cooldown = FloatProp->GetPropertyValue_InContainer(ElemPtr);
			}
		}

		if (AnimObj)
		{
			OutAnimObjs.Add(AnimObj);
			OutWeights.Add(Weight);
			OutCooldowns.Add(Cooldown);
		}
	}

	return OutAnimObjs.Num() > 0;
}

void UGoldenActionDirectorComponent::DebugPrint(const FString& Msg) const
{
	if (!bDebug) return;

	UE_LOG(LogTemp, Log, TEXT("[Golden] %s"), *Msg);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1, 2.0f,
			FColor::Cyan,
			FString::Printf(TEXT("[Golden] %s"), *Msg)
		);
	}
}
