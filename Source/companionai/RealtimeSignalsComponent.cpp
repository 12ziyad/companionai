#include "RealtimeSignalsComponent.h"
#include "Math/UnrealMathUtility.h"

URealtimeSignalsComponent::URealtimeSignalsComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void URealtimeSignalsComponent::BeginPlay()
{
	Super::BeginPlay();
}

void URealtimeSignalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Debug override so you can test instantly
	if (bDebugOverride)
	{
		bUserTalking = DebugUserTalking;
		UserEnergy = DebugUserEnergy;

		bAITalking = DebugAITalking;
		AIEnergy = DebugAIEnergy;

		InteractionMode = DebugMode;
		SpeakingStyle = DebugSpeakingStyle;

		ProceduralSuppressAlpha = FMath::Clamp(DebugProceduralSuppress, 0.f, 1.f);
	}
}

void URealtimeSignalsComponent::ToggleDebugUserTalking()
{
	bDebugOverride = true;
	DebugUserTalking = !DebugUserTalking;

	if (DebugUserTalking)
	{
		DebugAITalking = false;
	}
}

void URealtimeSignalsComponent::ToggleDebugAITalking()
{
	bDebugOverride = true;
	DebugAITalking = !DebugAITalking;

	if (DebugAITalking)
	{
		DebugUserTalking = false;
	}
}

void URealtimeSignalsComponent::CycleDebugSpeakingStyle()
{
	bDebugOverride = true;

	DebugSpeakingStyle = (DebugSpeakingStyle == EDebugSpeakingStyle::Talk)
		? EDebugSpeakingStyle::LowKey
		: EDebugSpeakingStyle::Talk;
}

// ===============================
// Runtime setters (Flow uses these)
// ===============================

void URealtimeSignalsComponent::UseRuntimeSignals(bool bEnableRuntime)
{
	bDebugOverride = !bEnableRuntime;
}

void URealtimeSignalsComponent::SetInteractionModeRuntime(EInteractionMode Mode)
{
	InteractionMode = Mode;
}

void URealtimeSignalsComponent::SetUserTalkingRuntime(bool bTalking, float Energy01)
{
	bUserTalking = bTalking;
	UserEnergy = FMath::Clamp(Energy01, 0.f, 1.f);

	if (bTalking)
	{
		bAITalking = false;
		AIEnergy = 0.f;
	}
}

void URealtimeSignalsComponent::SetAITalkingRuntime(bool bTalking, float Energy01)
{
	bAITalking = bTalking;
	AIEnergy = FMath::Clamp(Energy01, 0.f, 1.f);

	if (bTalking)
	{
		bUserTalking = false;
		UserEnergy = 0.f;
	}
}

void URealtimeSignalsComponent::SetSpeakingStyleRuntime(EDebugSpeakingStyle Style)
{
	SpeakingStyle = Style;
}

void URealtimeSignalsComponent::SetProceduralSuppression(float Alpha01)
{
	ProceduralSuppressAlpha = FMath::Clamp(Alpha01, 0.f, 1.f);
}
