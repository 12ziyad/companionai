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
	}
}

void URealtimeSignalsComponent::ToggleDebugUserTalking()
{
	bDebugOverride = true;
	DebugUserTalking = !DebugUserTalking;

	// User talking wins → AI stops
	if (DebugUserTalking)
	{
		DebugAITalking = false;
	}
}

void URealtimeSignalsComponent::ToggleDebugAITalking()
{
	bDebugOverride = true;
	DebugAITalking = !DebugAITalking;

	// AI talking → User stops
	if (DebugAITalking)
	{
		DebugUserTalking = false;
	}
}

void URealtimeSignalsComponent::CycleDebugSpeakingStyle()
{
	bDebugOverride = true;

	if (DebugSpeakingStyle == EDebugSpeakingStyle::Talk)
	{
		DebugSpeakingStyle = EDebugSpeakingStyle::LowKey;
	}
	else
	{
		DebugSpeakingStyle = EDebugSpeakingStyle::Talk;
	}
}

// ===============================
// Runtime setters (Flow uses these)
// ===============================

void URealtimeSignalsComponent::UseRuntimeSignals(bool bEnableRuntime)
{
	// Enable runtime → disable debug override so it won't stomp values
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

	// User talking wins → AI stops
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

	// AI talking → User stops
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
