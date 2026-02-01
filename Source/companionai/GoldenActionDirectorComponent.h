#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"

// ✅ Put normal includes BEFORE generated.h
#include "CompanionActionLibrary.h"
#include "CompanionAIIntentTypes.h"

#include "GoldenActionDirectorComponent.generated.h"  // ✅ MUST BE LAST include

class USkeletalMeshComponent;
class UAnimInstance;
class UAnimMontage;
class UAnimSequenceBase;


UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UGoldenActionDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGoldenActionDirectorComponent();

protected:
	virtual void BeginPlay() override;

public:
	// ✅ This is what your ConvFlow calls:
	// GoldenDirector->RequestActionsFromAI(Env);
	UFUNCTION(BlueprintCallable, Category = "Golden|AI")
	void RequestActionsFromAI(const FAIIntentEnvelope& Env);

	// ✅ Your ConvFlow calls this on user interruption:
	// GoldenDirector->ClearRequestedActions();
	UFUNCTION(BlueprintCallable, Category = "Golden|AI")
	void ClearRequestedActions();

private:
	// --- Setup ---
	UPROPERTY(EditAnywhere, Category = "Golden|Library")
	TObjectPtr<UCompanionActionLibrary> ActionLibrary = nullptr;

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	FName SlotName = TEXT("DefaultSlot");

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	FName BodyMeshComponentName = TEXT("Mesh");

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	float OneShotBlendIn = 0.08f;

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	float OneShotBlendOut = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	float OneShotPlayRate = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Golden|Anim")
	int32 OneShotLoopCount = 1;

	// --- Chances ---
	UPROPERTY(EditAnywhere, Category = "Golden|Chances", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GreetChance = 0.55f;

	UPROPERTY(EditAnywhere, Category = "Golden|Chances", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float LaughChance = 0.30f;

	// --- Cooldowns ---
	UPROPERTY(EditAnywhere, Category = "Golden|Cooldowns", meta = (ClampMin = "0.0"))
	float GreetCooldownSeconds = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Golden|Cooldowns", meta = (ClampMin = "0.0"))
	float LaughCooldownSeconds = 8.0f;

	// --- Thresholds ---
	UPROPERTY(EditAnywhere, Category = "Golden|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinActionStrengthToPlay = 0.65f;

	UPROPERTY(EditAnywhere, Category = "Golden|Thresholds", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinIntensityToPlay = 0.55f;

	// --- Debug ---
	UPROPERTY(EditAnywhere, Category = "Golden|Debug")
	bool bDebug = true;

	// Internal cache
	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> CachedMesh = nullptr;

	UPROPERTY(Transient)
	TObjectPtr<UAnimInstance> CachedAnimInstance = nullptr;

	// Cooldown tracker
	TMap<FName, float> TagNextAllowedTime;

	// Anti-spam
	FString LastDisplayText;

private:
	void CacheMeshAndAnim();

	// Play
	void TryPlayTag(FName Tag);

	// Choose tag STRICTLY
	FName ChooseTagFromEnvelope(const FAIIntentEnvelope& Env) const;

	// Cooldowns
	bool IsAllowedByCooldown(FName Tag, float CooldownSeconds) const;
	void SetCooldown(FName Tag, float CooldownSeconds);

	// Read ActionLibrary.Actions (reflection-based, safe)
	bool ResolveActionsForTag(
		FName DesiredTag,
		TArray<UObject*>& OutAnimObjs,
		TArray<float>& OutWeights,
		TArray<float>& OutCooldowns
	) const;

	// Debug helper
	void DebugPrint(const FString& Msg) const;
};
