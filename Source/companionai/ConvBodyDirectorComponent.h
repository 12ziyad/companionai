#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ConvBodyDirectorComponent.generated.h"

class URealtimeSignalsComponent;
class UAnimMontage;
class UAnimInstance;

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

// ✅ NEW: intensity tiers (simple 3 buckets)
UENUM(BlueprintType)
enum class EIntensityTier : uint8
{
	Low  UMETA(DisplayName = "Low"),
	Mid  UMETA(DisplayName = "Mid"),
	High UMETA(DisplayName = "High"),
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

	void ForceListening(float UserEnergy, float DeltaTime);
	void EnterThinking();
	void EnterSpeaking();
	void EnterRecover();
	void EnterIdle();

	void UpdateSimpleNod(float DeltaTime, float UserEnergy);
	float EvalNod01(float T01) const;

	// ✅ NEW: gestures
	EIntensityTier ComputeIntensityTier(float AIEnergy01) const;
	void UpdateSpeakingGestures(float DeltaTime, float AIEnergy01);
	bool TryPlayGestureFromTier(EIntensityTier Tier);
	UAnimInstance* GetOwnerAnimInstance() const;
	void ResetGestureSchedule();

private:
	UPROPERTY(Transient)
	TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|State", meta = (AllowPrivateAccess = "true"))
	EConversationBodyState State = EConversationBodyState::Idle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body|Timing", meta = (AllowPrivateAccess = "true"))
	float ThinkingMin = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body|Timing", meta = (AllowPrivateAccess = "true"))
	float ThinkingMax = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Body|Timing", meta = (AllowPrivateAccess = "true"))
	float RecoverDuration = 0.6f;

	float StateTimer = 0.f;
	float ThinkingTarget = 0.6f;

public:
	// ===== Outputs to AnimBP =====
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float ListenAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float SpeakAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float LookAtAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadCadenceAmp = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float HeadCadenceSpeed = 0.f;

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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	int32 BackchannelPulse = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	EBackchannelType BackchannelType = EBackchannelType::None;

	// ✅ already in your code
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	bool bSpeakLowKey = false;

	// ✅ NEW: for debug/UI if you want
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	EIntensityTier IntensityTier = EIntensityTier::Low;

private:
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

	float WaitTimer = 0.f;
	float NextWait = 1.4f;

	bool  bNodActive = false;
	float NodTime = 0.f;
	float NodDuration = 0.7f;
	float NodAmpDeg = 4.f;
	int32 NodCycles = 1;

	// ===========================
	// ✅ NEW: Gesture Scheduling
	// ===========================
	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Intensity")
	float TierLowMax = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Intensity")
	float TierMidMax = 0.70f;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	float GestureCooldownMin = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	float GestureCooldownMax = 4.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	bool bAllowGesturesWhileSpeaking = true;

	// Put Montages here later (Step 2)
	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	TArray<TObjectPtr<UAnimMontage>> Gestures_Low;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	TArray<TObjectPtr<UAnimMontage>> Gestures_Mid;

	UPROPERTY(EditAnywhere, Category = "Body|Speaking|Gestures")
	TArray<TObjectPtr<UAnimMontage>> Gestures_High;

	float GestureTimer = 0.f;
	float NextGestureAt = 9999.f;

	UPROPERTY(Transient)
	TObjectPtr<UAnimMontage> LastGesturePlayed = nullptr;
};
