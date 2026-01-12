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

	// Step 1: debug override so you can test instantly
	if (bDebugOverride)
	{
		bUserTalking = DebugUserTalking;
		UserEnergy = DebugUserEnergy;

		bAITalking = DebugAITalking;
		AIEnergy = DebugAIEnergy;

		InteractionMode = DebugMode;
	}
}
