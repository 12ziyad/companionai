#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CompanionActionLibrary.h"
#include "GoldenActionDirectorComponent.generated.h"

class URealtimeSignalsComponent;
class USkeletalMeshComponent;
class UAnimInstance;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UGoldenActionDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGoldenActionDirectorComponent();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
	// =========================
	// SET IN BP (IMPORTANT)
	// =========================
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Library")
	TObjectPtr<UCompanionActionLibrary> ActionLibrary = nullptr;

	// Slot name used by Dynamic Montages
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Anim")
	FName SlotName = TEXT("DefaultSlot");

	// How often director "thinks"
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Timing")
	float ThinkInterval = 0.25f;

	// Random reaction chances per state
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Chances")
	float IdleReactionChancePerThink = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Chances")
	float ListeningReactionChancePerThink = 0.06f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Chances")
	float SpeakingReactionChancePerThink = 0.04f;

	// Global cooldown so it doesn't spam
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Timing")
	float CooldownGlobalSeconds = 1.5f;

	// Dynamic montage settings
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Anim")
	float OneShotBlendIn = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Anim")
	float OneShotBlendOut = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Anim")
	float OneShotPlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Anim")
	int32 OneShotLoopCount = 1;

	// Debug text on screen
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Golden|Debug")
	bool bDebug = true;

private:
	UPROPERTY()
	URealtimeSignalsComponent* Signals = nullptr;

	UPROPERTY()
	USkeletalMeshComponent* SkelMesh = nullptr;

	UPROPERTY()
	UAnimInstance* AnimInst = nullptr;

	float ThinkAccumulator = 0.0f;
	float GlobalCooldownRemaining = 0.0f;

	// cooldown per library entry index
	TMap<int32, float> EntryCooldownRemaining;

private:
	void CacheRefs();
	void UpdateCooldowns(float DeltaTime);

	void DirectorThink();

	ECompanionActionGroup GetCurrentGroup() const;
	float GetChanceForGroup(ECompanionActionGroup Group) const;

	bool TryPlayRandomAction(ECompanionActionGroup Group);
	int32 PickWeightedIndex(const TArray<int32>& Candidates) const;

	bool PlayOneShot(UAnimSequenceBase* Anim);

	void DebugPrint(const FString& Msg) const;
};
