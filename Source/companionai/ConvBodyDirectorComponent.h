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

	// Finds RealtimeSignals component on same actor
	void CacheSignals();

	// Core state machine update
	void UpdateStateMachine(float DeltaTime);

	// State decisions
	void ForceListening(float UserEnergy, float DeltaTime);
	void EnterThinking();
	void EnterSpeaking();
	void EnterRecover();
	void EnterIdle();

	// Listening behavior layers
	void UpdateMicroBackchannel(float DeltaTime, float UserEnergy);
	void TryMediumBackchannel(float DeltaTime, float UserEnergy);
	void UpdateGlanceAway(float DeltaTime, float UserEnergy);

private:
	UPROPERTY(Transient)
	TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;

	// ===== State =====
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

	// ===== Outputs to AnimBP =====
public:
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

	// ✅ NEW: final degrees computed in C++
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

	// Backchannel trigger (AnimBP listens for Pulse increments)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	int32 BackchannelPulse = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	EBackchannelType BackchannelType = EBackchannelType::None;

	// ===== Medium Backchannel tuning (animation triggers) =====
private:
	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Medium")
	float MediumCooldownMin = 3.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Medium")
	float MediumCooldownMax = 7.0f;

	float MediumCooldown = 0.f;

	// ===== Micro Backchannel tuning (procedural pulses) =====
	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Micro")
	float MicroCooldownMin = 0.8f;

	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Micro")
	float MicroCooldownMax = 2.2f;

	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Micro")
	float MicroPulseDurationMin = 0.10f;

	UPROPERTY(EditAnywhere, Category = "Body|Backchannel|Micro")
	float MicroPulseDurationMax = 0.18f;

	float MicroCooldown = 0.f;
	float MicroPulseRemaining = 0.f;

	// ===== Glance Away tuning =====
	UPROPERTY(EditAnywhere, Category = "Body|GlanceAway")
	float GlanceCooldownMin = 5.0f;

	UPROPERTY(EditAnywhere, Category = "Body|GlanceAway")
	float GlanceCooldownMax = 10.0f;

	UPROPERTY(EditAnywhere, Category = "Body|GlanceAway")
	float GlanceDurationMin = 0.30f;

	UPROPERTY(EditAnywhere, Category = "Body|GlanceAway")
	float GlanceDurationMax = 0.60f;

	float GlanceCooldown = 0.f;
	float GlanceRemaining = 0.f;

	// ===== Listening drift/time =====
	float ListeningTime = 0.f;
	float DriftSeed = 0.f;
};
