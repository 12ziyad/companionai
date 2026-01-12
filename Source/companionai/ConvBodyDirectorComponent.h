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
	void ForceListening();
	void EnterThinking();
	void EnterSpeaking();
	void EnterRecover();
	void EnterIdle();

	// Backchannel logic (rare reactions during listening)
	void TryBackchannel(float DeltaTime, bool bUserTalking, float UserEnergy);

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

	// ===== Outputs to AnimBP (we will wire later) =====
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

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float BrowAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float MouthAlpha = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	float ShoulderMicroAlpha = 0.f;

	// Backchannel trigger
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	int32 BackchannelPulse = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Body|Outputs")
	EBackchannelType BackchannelType = EBackchannelType::None;

	// ===== Backchannel tuning =====
private:
	UPROPERTY(EditAnywhere, Category = "Body|Backchannel")
	float BackchannelCooldownMin = 2.0f;

	UPROPERTY(EditAnywhere, Category = "Body|Backchannel")
	float BackchannelCooldownMax = 5.0f;

	float BackchannelCooldown = 0.f;
};
