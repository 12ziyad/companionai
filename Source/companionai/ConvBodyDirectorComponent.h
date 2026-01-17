#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ConvBodyDirectorComponent.generated.h"

class URealtimeSignalsComponent;

UENUM(BlueprintType)
enum class EConversationBodyState : uint8
{
	Idle      UMETA(DisplayName = "Idle"),
	Listening UMETA(DisplayName = "Listening"),
	Thinking  UMETA(DisplayName = "Thinking"),
	Speaking  UMETA(DisplayName = "Speaking"),
	Recover   UMETA(DisplayName = "Recover")
};

UENUM(BlueprintType)
enum class EBackchannelType : uint8
{
	None UMETA(DisplayName = "None"),
	Nod  UMETA(DisplayName = "Nod"),
	Tilt UMETA(DisplayName = "Tilt")
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UConvBodyDirectorComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UConvBodyDirectorComponent();

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	void CacheSignals();
	void UpdateStateMachine(float DeltaTime);

	// State decisions
	void ForceListening(float UserEnergy, float DeltaTime);
	void EnterThinking();
	void EnterSpeaking();
	void EnterRecover();
	void EnterIdle();

	// Simple nod loop (Listening only)
	void UpdateSimpleNod(float DeltaTime, float UserEnergy);
	float EvalNod01(float T01) const;

	// Output helper
	void ClearOutputsIdle();

public:
	// ✅ Debug / Manual control (so you can bind to Key T)
	UFUNCTION(BlueprintCallable, Category = "Body|Debug")
	void ToggleDebugForceListening();

	UFUNCTION(BlueprintCallable, Category = "Body|Debug")
	void SetDebugForceListening(bool bEnable);

	UFUNCTION(BlueprintCallable, Category = "Body|Debug")
	bool IsDebugForceListening() const { return bDebugForceListening; }

	// Optional: Set energy when debug listening is active
	UFUNCTION(BlueprintCallable, Category = "Body|Debug")
	void SetDebugListeningEnergy(float InEnergy);

	// ===== Outputs to AnimBP =====
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|State")
	EConversationBodyState State = EConversationBodyState::Idle;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float ListenAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float SpeakAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float LookAtAlpha = 0.f;

	// Speaking cadence (keep for later)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadCadenceAmp = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadCadenceSpeed = 0.f;

	// Head rotation outputs used by ModifyBone
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadPitchDeg = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadYawDeg = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float BrowAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float MouthAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float ShoulderMicroAlpha = 0.f;

	// Backchannel trigger (kept for future)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	int32 BackchannelPulse = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	EBackchannelType BackchannelType = EBackchannelType::None;

private:
	UPROPERTY(Transient)
	TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;

	// ===== Timing =====
	UPROPERTY(EditAnywhere, Category = "Body|Timing")
	float ThinkingMin = 0.4f;

	UPROPERTY(EditAnywhere, Category = "Body|Timing")
	float ThinkingMax = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Timing")
	float RecoverDuration = 0.6f;

	float StateTimer = 0.f;
	float ThinkingTarget = 0.6f;

	// ===== Debug =====
	UPROPERTY(EditAnywhere, Category = "Body|Debug")
	bool bDebugForceListening = false;

	UPROPERTY(EditAnywhere, Category = "Body|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebugListeningEnergy = 0.55f;

	// ===== Simple Listening Nod Tuning =====
	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float WaitMin = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float WaitMax = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float NodDurMin = 0.45f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float NodDurMax = 0.95f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float NodAmpMinDeg = 2.5f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float NodAmpMaxDeg = 7.5f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float DoubleNodChance = 0.20f;

	UPROPERTY(EditAnywhere, Category = "Body|Listening|SimpleNod")
	float HeavyNodChance = 0.10f;

	// ===== Simple Nod Runtime =====
	float WaitTimer = 0.f;
	float NextWait = 1.4f;

	bool  bNodActive = false;
	float NodTime = 0.f;
	float NodDuration = 0.7f;
	float NodAmpDeg = 4.f;
	int32 NodCycles = 1; // 1=single, 2=double
};
