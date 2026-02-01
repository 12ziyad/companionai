#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "RealtimeSignalsComponent.generated.h"

UENUM(BlueprintType)
enum class EInteractionMode : uint8
{
	Voice UMETA(DisplayName = "Voice"),
	Typed UMETA(DisplayName = "Typed")
};

UENUM(BlueprintType)
enum class EDebugSpeakingStyle : uint8
{
	Talk   UMETA(DisplayName = "Talk"),
	LowKey UMETA(DisplayName = "LowKey")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API URealtimeSignalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URealtimeSignalsComponent();

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// ===== Runtime signals (read by AnimBP / Director) =====
	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	bool bUserTalking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Signals", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float UserEnergy = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	bool bAITalking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Signals", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AIEnergy = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	EInteractionMode InteractionMode = EInteractionMode::Voice;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	EDebugSpeakingStyle SpeakingStyle = EDebugSpeakingStyle::Talk;

	// ✅ NEW: procedural suppression (AnimBP reads this)
	UPROPERTY(BlueprintReadOnly, Category = "Signals|Procedural", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ProceduralSuppressAlpha = 0.0f; // 0 = normal, 1 = fully suppressed

	// ===== Debug Override =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	bool bDebugOverride = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	bool DebugUserTalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebugUserEnergy = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	bool DebugAITalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebugAIEnergy = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	EInteractionMode DebugMode = EInteractionMode::Voice;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	EDebugSpeakingStyle DebugSpeakingStyle = EDebugSpeakingStyle::Talk;

	// ✅ NEW debug knob
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebugProceduralSuppress = 0.0f;

	// ===== Debug helper functions =====
	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void ToggleDebugUserTalking();

	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void ToggleDebugAITalking();

	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void CycleDebugSpeakingStyle();

	// ===== Runtime setters (Flow / AI uses these) =====
	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void UseRuntimeSignals(bool bEnableRuntime);

	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void SetInteractionModeRuntime(EInteractionMode Mode);

	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void SetUserTalkingRuntime(bool bTalking, float Energy01 = 0.5f);

	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void SetAITalkingRuntime(bool bTalking, float Energy01 = 0.6f);

	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void SetSpeakingStyleRuntime(EDebugSpeakingStyle Style);

	// ✅ NEW: runtime control for suppression
	UFUNCTION(BlueprintCallable, Category = "Signals|Runtime")
	void SetProceduralSuppression(float Alpha01);

	// ===== Tiny helpers =====
	UFUNCTION(BlueprintPure, Category = "Signals")
	bool IsUserTalking() const { return bUserTalking; }

	UFUNCTION(BlueprintPure, Category = "Signals")
	bool IsAITalking() const { return bAITalking; }
};
