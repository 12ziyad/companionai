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

	// ===== Debug helper functions (optional) =====
	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void ToggleDebugUserTalking();

	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void ToggleDebugAITalking();

	UFUNCTION(BlueprintCallable, Category = "Signals|Debug")
	void CycleDebugSpeakingStyle();
};
