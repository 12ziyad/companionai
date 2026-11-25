#include "GoldenActionDirectorComponent.h"

#include "Engine/Engine.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"

#include "CompanionActionLibrary.h"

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
	// No queue; just clear last-play memory if you want
	LastPlayedTag = NAME_None;
	LastPlayedTime = -9999.f;
	DebugPrint(TEXT("ClearRequestedActions()"));
}

void UGoldenActionDirectorComponent::PlayActionTag(FName Tag, float Strength01)
{
	CacheMeshAndAnim();

	if (Tag.IsNone() || Tag == FName(TEXT("None")))
	{
		DebugPrint(TEXT("PlayActionTag: Tag=None"));
		return;
	}

	// Optional strength gate (AI returns 0..1)
	const float S = FMath::Clamp(Strength01, 0.f, 1.f);
	if (S < 0.55f)
	{
		DebugPrint(FString::Printf(TEXT("PlayActionTag: strength %.2f < 0.55 -> skip"), S));
		return;
	}

	TryPlayTagInternal(Tag);
}

void UGoldenActionDirectorComponent::TryPlayTagInternal(FName Tag)
{
	if (!CachedMesh || !CachedAnimInstance)
	{
		DebugPrint(TEXT("TryPlayTagInternal: Missing mesh/anim instance"));
		return;
	}

	if (!ActionLibrary)
	{
		DebugPrint(TEXT("TryPlayTagInternal: Missing ActionLibrary (assign DA_GoldenActions)"));
		return;
	}

	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.f;

	// Tiny anti-spam: same tag cannot repeat instantly even if cooldown=0
	if (Tag == LastPlayedTag && (Now - LastPlayedTime) < 1.25f)
	{
		DebugPrint(TEXT("TryPlayTagInternal: same tag too soon -> skip"));
		return;
	}

	// Gather candidates
	TArray<const FCompanionActionDef*> Candidates;
	if (!ActionLibrary->GetCandidatesByTag(Tag, Candidates) || Candidates.Num() == 0)
	{
		DebugPrint(FString::Printf(TEXT("TryPlayTagInternal: Tag '%s' not found in DA"), *Tag.ToString()));
		return;
	}
	const USkeleton* BodySkeleton = CachedMesh->GetSkeletalMeshAsset()->GetSkeleton();
	Candidates.RemoveAll([BodySkeleton](const FCompanionActionDef* Action)
	{
		return !Action || !Action->Anim || Action->Anim->GetSkeleton() != BodySkeleton;
	});
	if (Candidates.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Golden] %s has no clip retargeted to %s"), *Tag.ToString(), *GetNameSafe(BodySkeleton));
		return;
	}

	// Weighted pick
	float Total = 0.f;
	for (const FCompanionActionDef* D : Candidates)
	{
		Total += FMath::Max(0.001f, D ? D->Weight : 1.f);
	}
	float Pick = FMath::FRand() * Total;

	int32 Index = 0;
	for (int32 i = 0; i < Candidates.Num(); i++)
	{
		const float W = FMath::Max(0.001f, Candidates[i]->Weight);
		Pick -= W;
		if (Pick <= 0.f) { Index = i; break; }
	}

	const FCompanionActionDef* Def = Candidates.IsValidIndex(Index) ? Candidates[Index] : nullptr;
	if (!Def || !Def->Anim)
	{
		DebugPrint(TEXT("TryPlayTagInternal: Candidate anim null"));
		return;
	}

	// Cooldown
	const float CooldownToUse = FMath::Max(0.f, Def->CooldownSeconds);
	if (!IsAllowedByCooldown(Tag, CooldownToUse))
	{
		DebugPrint(FString::Printf(TEXT("TryPlayTagInternal: '%s' blocked by cooldown"), *Tag.ToString()));
		return;
	}

	// Play as dynamic montage on slot
	DebugPrint(FString::Printf(TEXT("Play Tag=%s Anim=%s Slot=%s"), *Tag.ToString(), *Def->Anim->GetName(), *SlotName.ToString()));

	UAnimMontage* Dyn = CachedAnimInstance->PlaySlotAnimationAsDynamicMontage(
		Def->Anim,
		SlotName,
		OneShotBlendIn,
		OneShotBlendOut,
		OneShotPlayRate,
		OneShotLoopCount
	);

	if (Dyn)
	{
		SetCooldown(Tag, CooldownToUse);
		LastPlayedTag = Tag;
		LastPlayedTime = Now;
	}
	else
	{
		DebugPrint(TEXT("Dynamic montage failed (Slot mismatch / slot not in AnimBP?)"));
	}
}

void UGoldenActionDirectorComponent::CacheMeshAndAnim()
{
	AActor* Owner = GetOwner();
	if (!Owner) return;
	// MetaHumans have separate face and clothing meshes in addition to the body.
	TArray<USkeletalMeshComponent*> Meshes;
	Owner->GetComponents<USkeletalMeshComponent>(Meshes);
	CachedMesh = nullptr;
	CachedAnimInstance = nullptr;
	static const FName MetaHumanBodyName(TEXT("Body"));
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (!Mesh || !Mesh->GetSkeletalMeshAsset()) continue;
		if (Mesh->GetFName() == BodyMeshComponentName)
		{
			CachedMesh = Mesh;
			break;
		}
		if (Mesh->GetFName() == MetaHumanBodyName)
		{
			CachedMesh = Mesh;
		}
	}

	if (!CachedMesh)
	{
		if (const ACharacter* Character = Cast<ACharacter>(Owner))
		{
			CachedMesh = Character->GetMesh();
		}
		else if (Meshes.Num() == 1)
		{
			CachedMesh = Meshes[0];
		}
	}

	if (!CachedMesh || !CachedMesh->GetSkeletalMeshAsset())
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

void UGoldenActionDirectorComponent::DebugPrint(const FString& Msg) const
{
	if (!bDebug) return;

	UE_LOG(LogTemp, Log, TEXT("[Golden] %s"), *Msg);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.0f, FColor::Cyan, FString::Printf(TEXT("[Golden] %s"), *Msg));
	}
}
