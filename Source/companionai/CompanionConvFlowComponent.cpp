#include "CompanionConvFlowComponent.h"

#include "TypedChatUIComponent.h"
#include "RealtimeSignalsComponent.h"
#include "CompanionAIClientComponent.h"

#include "Engine/World.h"
#include "TimerManager.h"

UCompanionConvFlowComponent::UCompanionConvFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = false; // we run purely on events + timers
}

void UCompanionConvFlowComponent::BeginPlay()
{
	Super::BeginPlay();

	CacheRefs();

	if (TypedUI)
	{
		TypedUI->OnTypedMessageSubmitted.AddDynamic(this, &UCompanionConvFlowComponent::HandleTypedSubmit);
	}

	if (AIClient)
	{
		AIClient->OnAIReply.AddDynamic(this, &UCompanionConvFlowComponent::HandleAIReply);
		AIClient->OnAIError.AddDynamic(this, &UCompanionConvFlowComponent::HandleAIError);
	}
}

void UCompanionConvFlowComponent::CacheRefs()
{
	if (!GetOwner()) return;

	TypedUI = GetOwner()->FindComponentByClass<UTypedChatUIComponent>();
	Signals = GetOwner()->FindComponentByClass<URealtimeSignalsComponent>();
	AIClient = GetOwner()->FindComponentByClass<UCompanionAIClientComponent>();
}

void UCompanionConvFlowComponent::HandleTypedSubmit(const FString& Message)
{
	CacheRefs();
	if (!AIClient || !Signals || !TypedUI) return;

	// interruption rule: new human input cancels everything
	StopStreaming();
	AIClient->CancelCurrentRequest();

	ApplyTypedMode();
	ApplyUserImpulse();

	// bubble already shows user msg from TypedChatUI SubmitText()
	AIClient->SendTextToAI(Message);
}

void UCompanionConvFlowComponent::ApplyTypedMode()
{
	Signals->UseRuntimeSignals(true);
	Signals->SetInteractionModeRuntime(EInteractionMode::Typed);
	Signals->SetSpeakingStyleRuntime(EDebugSpeakingStyle::Talk);
}

void UCompanionConvFlowComponent::ApplyUserImpulse()
{
	Signals->SetUserTalkingRuntime(true, UserImpulseEnergy);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UserImpulseTimer);
		World->GetTimerManager().SetTimer(
			UserImpulseTimer,
			this,
			&UCompanionConvFlowComponent::EndUserImpulse,
			UserImpulseSeconds,
			false
		);
	}
}

void UCompanionConvFlowComponent::EndUserImpulse()
{
	if (!Signals) return;
	Signals->SetUserTalkingRuntime(false, 0.f);
}

void UCompanionConvFlowComponent::HandleAIReply(const FString& ReplyText)
{
	CacheRefs();
	if (!Signals || !TypedUI) return;

	StartStreaming(ReplyText);
}

void UCompanionConvFlowComponent::HandleAIError(const FString& ErrorText)
{
	CacheRefs();
	if (!TypedUI || !Signals) return;

	StopStreaming();
	SetAISpeaking(false);

	// show error on bubble (don’t spam hide timer each tick)
	TypedUI->SetHeadBubbleText(FString::Printf(TEXT("⚠️ %s"), *ErrorText), true, 4.0f);
}

void UCompanionConvFlowComponent::StartStreaming(const FString& ReplyText)
{
	StopStreaming();

	FullReply = ReplyText;
	StreamIndex = 0;
	bStreaming = true;

	SetAISpeaking(true);

	// make sure bubble is visible and starts empty-ish
	TypedUI->SetHeadBubbleVisible(true);
	TypedUI->SetHeadBubbleText(TEXT(""), false);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			StreamTimer,
			this,
			&UCompanionConvFlowComponent::StreamStep,
			StreamTickInterval,
			true
		);
	}
}

void UCompanionConvFlowComponent::StopStreaming()
{
	bStreaming = false;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(StreamTimer);
	}

	FullReply.Empty();
	StreamIndex = 0;
}

void UCompanionConvFlowComponent::StreamStep()
{
	if (!bStreaming || FullReply.IsEmpty() || !TypedUI || !Signals)
	{
		StopStreaming();
		SetAISpeaking(false);
		return;
	}

	// chars per tick
	const float CharsPerTickF = StreamCharsPerSecond * StreamTickInterval;
	const int32 CharsPerTick = FMath::Max(1, FMath::RoundToInt(CharsPerTickF));

	StreamIndex = FMath::Min(StreamIndex + CharsPerTick, FullReply.Len());

	const FString Partial = FullReply.Left(StreamIndex);

	// update bubble WITHOUT restarting hide timer every tick
	TypedUI->SetHeadBubbleText(Partial, false);

	// keep AI speaking while streaming
	Signals->SetAITalkingRuntime(true, AIEnergyDuringStream);

	// end
	if (StreamIndex >= FullReply.Len())
	{
		StopStreaming();
		SetAISpeaking(false);

		// now set final text + start hide timer
		TypedUI->SetHeadBubbleText(Partial, true, AIAutoHideSeconds);
	}
}

void UCompanionConvFlowComponent::SetAISpeaking(bool bOn)
{
	if (!Signals) return;

	if (bOn)
	{
		Signals->SetAITalkingRuntime(true, AIEnergyDuringStream);
	}
	else
	{
		Signals->SetAITalkingRuntime(false, 0.f);
	}
}
