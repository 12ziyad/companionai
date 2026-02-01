#include "GoldenActionDirectorComponent.h"

#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Engine/Engine.h"

#include "RealtimeSignalsComponent.h"

UGoldenActionDirectorComponent::UGoldenActionDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UGoldenActionDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheRefs();
}

void UGoldenActionDirectorComponent::CacheRefs()
{
	if (!GetOwner()) return;

	Signals = GetOwner()->FindComponentByClass<URealtimeSignalsComponent>();

	// First skeletal mesh on owner (your screenshot shows Mesh(CharacterMesh0))
	SkelMesh = GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	if (SkelMesh)
	{
		AnimInst = SkelMesh->GetAnimInstance();
	}
}

void UGoldenActionDirectorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Signals || !SkelMesh)
	{
		CacheRefs();
	}

	// AnimInst can become valid later (after anim BP initializes)
	if (SkelMesh && !AnimInst)
	{
		AnimInst = SkelMesh->GetAnimInstance();
	}

	UpdateCooldowns(DeltaTime);

	ThinkAccumulator += DeltaTime;
	if (ThinkAccumulator >= ThinkInterval)
	{
		ThinkAccumulator = 0.0f;
		DirectorThink();
	}
}

void UGoldenActionDirectorComponent::UpdateCooldowns(float DeltaTime)
{
	GlobalCooldownRemaining = FMath::Max(0.0f, GlobalCooldownRemaining - DeltaTime);

	for (auto& Pair : EntryCooldownRemaining)
	{
		Pair.Value = FMath::Max(0.0f, Pair.Value - DeltaTime);
	}
}

ECompanionActionGroup UGoldenActionDirectorComponent::GetCurrentGroup() const
{
	if (!Signals) return ECompanionActionGroup::Idle;

	// AI talking => speaking
	if (Signals->bAITalking)
	{
		return ECompanionActionGroup::Speaking;
	}

	// User talking => listening
	if (Signals->bUserTalking)
	{
		return ECompanionActionGroup::Listening;
	}

	return ECompanionActionGroup::Idle;
}

float UGoldenActionDirectorComponent::GetChanceForGroup(ECompanionActionGroup Group) const
{
	switch (Group)
	{
	case ECompanionActionGroup::Idle:      return IdleReactionChancePerThink;
	case ECompanionActionGroup::Listening: return ListeningReactionChancePerThink;
	case ECompanionActionGroup::Speaking:  return SpeakingReactionChancePerThink;
	default: return 0.02f;
	}
}

void UGoldenActionDirectorComponent::DirectorThink()
{
	if (!ActionLibrary || ActionLibrary->Actions.Num() == 0) return;
	if (!AnimInst) return;

	// global cooldown
	if (GlobalCooldownRemaining > 0.0f) return;

	const ECompanionActionGroup Group = GetCurrentGroup();
	const float Chance = GetChanceForGroup(Group);

	// roll
	if (FMath::FRand() > Chance) return;

	// IMPORTANT: play actions from CURRENT GROUP (Idle/Listening/Speaking)
	const bool bPlayed = TryPlayRandomAction(Group);
	if (bPlayed)
	{
		GlobalCooldownRemaining = CooldownGlobalSeconds;
	}
}

bool UGoldenActionDirectorComponent::TryPlayRandomAction(ECompanionActionGroup Group)
{
	if (!ActionLibrary || !AnimInst) return false;

	TArray<int32> Candidates;
	Candidates.Reserve(ActionLibrary->Actions.Num());

	for (int32 i = 0; i < ActionLibrary->Actions.Num(); ++i)
	{
		const FCompanionActionEntry& E = ActionLibrary->Actions[i];

		if (E.Group != Group) continue;
		if (E.Kind != ECompanionActionKind::OneShot) continue;
		if (!E.Anim) continue;

		const float* Cd = EntryCooldownRemaining.Find(i);
		if (Cd && *Cd > 0.0f) continue;

		Candidates.Add(i);
	}

	if (Candidates.Num() == 0) return false;

	const int32 Pick = PickWeightedIndex(Candidates);
	if (!ActionLibrary->Actions.IsValidIndex(Pick)) return false;

	const FCompanionActionEntry& Entry = ActionLibrary->Actions[Pick];

	if (PlayOneShot(Entry.Anim))
	{
		EntryCooldownRemaining.FindOrAdd(Pick) = FMath::Max(0.0f, Entry.CooldownSeconds);

		DebugPrint(FString::Printf(TEXT("🎬 Golden: %s (%s)"),
			*Entry.Tag.ToString(),
			*UEnum::GetValueAsString(Group)));

		return true;
	}

	return false;
}

int32 UGoldenActionDirectorComponent::PickWeightedIndex(const TArray<int32>& Candidates) const
{
	if (!ActionLibrary || Candidates.Num() == 0) return -1;

	float Total = 0.0f;
	for (int32 idx : Candidates)
	{
		Total += FMath::Max(0.001f, ActionLibrary->Actions[idx].Weight);
	}

	float R = FMath::FRandRange(0.0f, Total);

	for (int32 idx : Candidates)
	{
		R -= FMath::Max(0.001f, ActionLibrary->Actions[idx].Weight);
		if (R <= 0.0f)
		{
			return idx;
		}
	}

	return Candidates.Last();
}

bool UGoldenActionDirectorComponent::PlayOneShot(UAnimSequenceBase* Anim)
{
	if (!AnimInst || !Anim) return false;

	// plays through Slot node in AnimGraph
	UAnimMontage* Dyn = AnimInst->PlaySlotAnimationAsDynamicMontage(
		Anim,
		SlotName,
		OneShotBlendIn,
		OneShotBlendOut,
		OneShotPlayRate,
		OneShotLoopCount
	);

	return (Dyn != nullptr);
}

void UGoldenActionDirectorComponent::DebugPrint(const FString& Msg) const
{
	if (!bDebug || !GEngine) return;

	GEngine->AddOnScreenDebugMessage(
		-1,
		1.5f,
		FColor::Cyan,
		Msg
	);
}
