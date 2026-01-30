#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CompanionConvFlowComponent.generated.h"

class UTypedChatUIComponent;
class URealtimeSignalsComponent;
class UCompanionAIClientComponent;

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UCompanionConvFlowComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCompanionConvFlowComponent();

protected:
	virtual void BeginPlay() override;

public:
	// === Tuning ===
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Signals")
	float UserImpulseEnergy = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Signals")
	float UserImpulseSeconds = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Streaming")
	float StreamCharsPerSecond = 35.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Streaming")
	float StreamTickInterval = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Streaming")
	float AIEnergyDuringStream = 0.65f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Bubble")
	float AIAutoHideSeconds = 6.0f;

	// ✅ NEW: keep AI "talking" true a bit after streaming finishes
	// (lets your speaking animation complete nicely)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Streaming")
	float AITalkTailSeconds = 0.55f;

	// ✅ NEW: enforce reply max lines (UI + behavior)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|ReplyRules")
	int32 MaxReplyLines = 4;

private:
	UPROPERTY(Transient) TObjectPtr<UTypedChatUIComponent> TypedUI = nullptr;
	UPROPERTY(Transient) TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;
	UPROPERTY(Transient) TObjectPtr<UCompanionAIClientComponent> AIClient = nullptr;

	FTimerHandle UserImpulseTimer;
	FTimerHandle StreamTimer;

	// ✅ NEW: tail stop timer
	FTimerHandle AITailTimer;

	FString FullReply;
	int32 StreamIndex = 0;
	bool bStreaming = false;

private:
	// typed submit
	UFUNCTION()
	void HandleTypedSubmit(const FString& Message);

	// ai callbacks
	UFUNCTION()
	void HandleAIReply(const FString& ReplyText);

	UFUNCTION()
	void HandleAIError(const FString& ErrorText);

	// streaming
	void StartStreaming(const FString& ReplyText);
	void StopStreaming();
	void StreamStep();

	// helpers
	void CacheRefs();
	void ApplyTypedMode();
	void ApplyUserImpulse();
	void EndUserImpulse();
	void SetAISpeaking(bool bOn);

	// ✅ NEW helpers
	FString EnforceReplyRules(const FString& InText) const;
	void ScheduleAISpeakingOff();
	void CancelAISpeakingOff();
};
