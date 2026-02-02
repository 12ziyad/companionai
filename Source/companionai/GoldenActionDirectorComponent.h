#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GoldenActionDirectorComponent.generated.h"

class USkeletalMeshComponent;
class UAnimInstance;
class UAnimSequenceBase;
class UAnimMontage;
class UCompanionActionLibrary;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UGoldenActionDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UGoldenActionDirectorComponent();

protected:
	virtual void BeginPlay() override;

public:
	// Assign your DA_GoldenActions here
	UPROPERTY(EditAnywhere, Category = "Golden|Library")
	TObjectPtr<UCompanionActionLibrary> ActionLibrary = nullptr;

	// Slot in AnimBP (DefaultSlot recommended)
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

	UPROPERTY(EditAnywhere, Category = "Golden|Debug")
	bool bDebug = true;

	// ✅ NEW: direct executor call
	UFUNCTION(BlueprintCallable, Category = "Golden|Actions")
	void PlayActionTag(FName Tag, float Strength01 = 1.0f);

	// For user interruption
	UFUNCTION(BlueprintCallable, Category = "Golden|Actions")
	void ClearRequestedActions();

private:
	UPROPERTY(Transient) TObjectPtr<USkeletalMeshComponent> CachedMesh = nullptr;
	UPROPERTY(Transient) TObjectPtr<UAnimInstance> CachedAnimInstance = nullptr;

	TMap<FName, float> TagNextAllowedTime;

	FName LastPlayedTag = NAME_None;
	float LastPlayedTime = -9999.f;

private:
	void CacheMeshAndAnim();

	bool IsAllowedByCooldown(FName Tag, float CooldownSeconds) const;
	void SetCooldown(FName Tag, float CooldownSeconds);

	void DebugPrint(const FString& Msg) const;

	// Internal play
	void TryPlayTagInternal(FName Tag);
};
