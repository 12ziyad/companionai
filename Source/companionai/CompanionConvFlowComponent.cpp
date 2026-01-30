#include "CompanionConvFlowComponent.h"

#include "TypedChatUIComponent.h"
#include "RealtimeSignalsComponent.h"
#include "CompanionAIClientComponent.h"

#include "Engine/World.h"
#include "TimerManager.h"

UCompanionConvFlowComponent::UCompanionConvFlowComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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
	CancelAISpeakingOff();
	SetAISpeaking(false);

	AIClient->CancelCurrentRequest();

	ApplyTypedMode();
	ApplyUserImpulse();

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

	const FString CleanReply = EnforceReplyRules(ReplyText);
	StartStreaming(CleanReply);
}

void UCompanionConvFlowComponent::HandleAIError(const FString& ErrorText)
{
	CacheRefs();
	if (!TypedUI || !Signals) return;

	StopStreaming();
	CancelAISpeakingOff();
	SetAISpeaking(false);

	TypedUI->SetHeadBubbleText(FString::Printf(TEXT("⚠️ %s"), *ErrorText), true, 4.0f);
}

FString UCompanionConvFlowComponent::EnforceReplyRules(const FString& InText) const
{
	FString S = InText;
	S.TrimStartAndEndInline();

	// Normalize line breaks
	S.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
	S.ReplaceInline(TEXT("\r"), TEXT("\n"));

	// Split lines
	TArray<FString> Lines;
	S.ParseIntoArrayLines(Lines, false);

	// Remove empty lines (optional: makes it cleaner)
	TArray<FString> CleanLines;
	for (FString L : Lines)
	{
		L.TrimStartAndEndInline();
		if (!L.IsEmpty())
		{
			CleanLines.Add(L);
		}
	}

	// Clamp to MaxReplyLines
	const int32 MaxLines = FMath::Max(1, MaxReplyLines);
	if (CleanLines.Num() > MaxLines)
	{
		CleanLines.SetNum(MaxLines);
	}

	// Rebuild
	FString Out;
	for (int32 i = 0; i < CleanLines.Num(); ++i)
	{
		Out += CleanLines[i];
		if (i < CleanLines.Num() - 1)
		{
			Out += TEXT("\n");
		}
	}

	Out.TrimStartAndEndInline();
	return Out;
}

void UCompanionConvFlowComponent::StartStreaming(const FString& ReplyText)
{
	StopStreaming();
	CancelAISpeakingOff();

	FullReply = ReplyText;
	StreamIndex = 0;
	bStreaming = true;

	SetAISpeaking(true);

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
		ScheduleAISpeakingOff();
		return;
	}

	const float CharsPerTickF = StreamCharsPerSecond * StreamTickInterval;
	const int32 CharsPerTick = FMath::Max(1, FMath::RoundToInt(CharsPerTickF));

	StreamIndex = FMath::Min(StreamIndex + CharsPerTick, FullReply.Len());

	const FString Partial = FullReply.Left(StreamIndex);

	TypedUI->SetHeadBubbleText(Partial, false);

	// keep AI speaking while streaming
	Signals->SetAITalkingRuntime(true, AIEnergyDuringStream);

	// finished streaming
	if (StreamIndex >= FullReply.Len())
	{
		StopStreaming();

		// final text + hide timer
		TypedUI->SetHeadBubbleText(Partial, true, AIAutoHideSeconds);

		// ✅ IMPORTANT: don't shut speaking instantly
		ScheduleAISpeakingOff();
	}
}

void UCompanionConvFlowComponent::ScheduleAISpeakingOff()
{
	CancelAISpeakingOff();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(
			AITailTimer,
			[this]()
			{
				SetAISpeaking(false);
			},
			FMath::Max(0.01f, AITalkTailSeconds),
			false
		);
	}
}

void UCompanionConvFlowComponent::CancelAISpeakingOff()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(AITailTimer);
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
