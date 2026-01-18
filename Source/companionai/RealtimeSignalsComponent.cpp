#include "RealtimeSignalsComponent.h"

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
