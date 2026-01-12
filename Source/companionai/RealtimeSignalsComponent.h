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

UCLASS(ClassGroup = (CompanionAI), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API URealtimeSignalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URealtimeSignalsComponent();

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	bool bUserTalking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	float UserEnergy = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	bool bAITalking = false;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	float AIEnergy = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Signals")
	EInteractionMode InteractionMode = EInteractionMode::Voice;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug")
	bool bDebugOverride = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (EditCondition = "bDebugOverride"))
	bool DebugUserTalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (EditCondition = "bDebugOverride", ClampMin = "0.0", ClampMax = "1.0"))
	float DebugUserEnergy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (EditCondition = "bDebugOverride"))
	bool DebugAITalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (EditCondition = "bDebugOverride", ClampMin = "0.0", ClampMax = "1.0"))
	float DebugAIEnergy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Signals|Debug", meta = (EditCondition = "bDebugOverride"))
	EInteractionMode DebugMode = EInteractionMode::Voice;

protected:
	virtual void BeginPlay() override;

public:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};
