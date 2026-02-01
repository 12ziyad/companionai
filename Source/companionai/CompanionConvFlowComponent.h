#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CompanionAIIntentTypes.h"
#include "CompanionConvFlowComponent.generated.h"

class UTypedChatUIComponent;
class URealtimeSignalsComponent;
class UCompanionAIClientComponent;
class UGoldenActionDirectorComponent;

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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Streaming")
	float AITalkTailSeconds = 0.55f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|ReplyRules")
	int32 MaxReplyLines = 4;

	// Debug logs in Output Log
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Flow|Debug")
	bool bDebugLogs = true;

private:
	UPROPERTY(Transient) TObjectPtr<UTypedChatUIComponent> TypedUI = nullptr;
	UPROPERTY(Transient) TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;
	UPROPERTY(Transient) TObjectPtr<UCompanionAIClientComponent> AIClient = nullptr;
	UPROPERTY(Transient) TObjectPtr<UGoldenActionDirectorComponent> GoldenDirector = nullptr;

	FTimerHandle UserImpulseTimer;
	FTimerHandle StreamTimer;
	FTimerHandle AITailTimer;

	FString FullReply;
	int32 StreamIndex = 0;
	bool bStreaming = false;

	FAIIntentEnvelope LastEnvelope;

private:
	UFUNCTION()
	void HandleTypedSubmit(const FString& Message);

	UFUNCTION()
	void HandleAIReply(const FString& ReplyText);

	UFUNCTION()
	void HandleAIError(const FString& ErrorText);

	void StartStreaming(const FString& ReplyText);
	void StopStreaming();
	void StreamStep();

	void CacheRefs();
	void ApplyTypedMode();
	void ApplyUserImpulse();
	void EndUserImpulse();
	void SetAISpeaking(bool bOn);

	FString EnforceReplyRules(const FString& InText) const;
	void ScheduleAISpeakingOff();
	void CancelAISpeakingOff();

	// === JSON Envelope Parsing (robust) ===
	static bool TryParseEnvelope(const FString& InText, FAIIntentEnvelope& OutEnv, FString& OutDisplayTextFallback);

	static ECompanionIntent ParseIntent(const FString& S);
	static ECompanionEmotion ParseEmotion(const FString& S);

	// Robust helpers
	static FString StripCodeFences(const FString& In);
	static bool ExtractFirstJsonObject(const FString& In, FString& OutJson);
};
