#include "CompanionConvFlowComponent.h"

#include "TypedChatUIComponent.h"
#include "RealtimeSignalsComponent.h"
#include "CompanionAIClientComponent.h"
#include "GoldenActionDirectorComponent.h"

#include "Engine/World.h"
#include "TimerManager.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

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
		AIClient->OnAIGesturePick.AddDynamic(this, &UCompanionConvFlowComponent::HandleAIGesturePick);
	}
}

void UCompanionConvFlowComponent::CacheRefs()
{
	if (!GetOwner()) return;

	TypedUI = GetOwner()->FindComponentByClass<UTypedChatUIComponent>();
	Signals = GetOwner()->FindComponentByClass<URealtimeSignalsComponent>();
	AIClient = GetOwner()->FindComponentByClass<UCompanionAIClientComponent>();
	GoldenDirector = GetOwner()->FindComponentByClass<UGoldenActionDirectorComponent>();
}

void UCompanionConvFlowComponent::HandleTypedSubmit(const FString& Message)
{
	CacheRefs();
	if (!AIClient || !Signals || !TypedUI) return;

	LastUserMessage = Message;

	// Interruption rule: new human input cancels everything
	StopStreaming();
	CancelAISpeakingOff();
	SetAISpeaking(false);

	if (GoldenDirector)
	{
		GoldenDirector->ClearRequestedActions();
	}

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

	// enforce UI rules
	FString Clean = EnforceReplyRules(ReplyText);

	// Stream the reply
	StartStreaming(Clean);

	// ✅ Immediately ask AI to choose ONE gesture using full DA catalog + context
	if (AIClient)
	{
		AIClient->SendGesturePickToAI(LastUserMessage, Clean);
	}
}

void UCompanionConvFlowComponent::HandleAIGesturePick(const FString& GestureJsonText)
{
	CacheRefs();
	if (!GoldenDirector || !AIClient) return;

	FName Tag = NAME_None;
	float Strength = 0.f;

	if (!TryParseGesturePickJson(GestureJsonText, Tag, Strength))
	{
		// If parsing fails, do nothing (prefer none)
		return;
	}

	if (Tag.IsNone() || Tag == FName(TEXT("None")))
	{
		return;
	}

	GoldenDirector->PlayActionTag(Tag, Strength);

	// Give AI a tiny “recent gesture” hint to reduce repeats
	if (UWorld* World = GetWorld())
	{
		const float Now = World->GetTimeSeconds();
		AIClient->SetRecentGestureSummary(
			FString::Printf(TEXT("Just played Tag=%s at t=%.1fs. Avoid repeating same gesture immediately; respect DA cooldowns."), *Tag.ToString(), Now)
		);
	}
}

void UCompanionConvFlowComponent::HandleAIError(const FString& ErrorText)
{
	CacheRefs();
	if (!TypedUI || !Signals) return;

	StopStreaming();
	CancelAISpeakingOff();
	SetAISpeaking(false);

	if (GoldenDirector)
	{
		GoldenDirector->ClearRequestedActions();
	}

	TypedUI->SetHeadBubbleText(FString::Printf(TEXT("⚠️ %s"), *ErrorText), true, 4.0f);
}

FString UCompanionConvFlowComponent::EnforceReplyRules(const FString& InText) const
{
	FString S = InText;
	S.TrimStartAndEndInline();

	S.ReplaceInline(TEXT("\r\n"), TEXT("\n"));
	S.ReplaceInline(TEXT("\r"), TEXT("\n"));

	TArray<FString> Lines;
	S.ParseIntoArrayLines(Lines, false);

	TArray<FString> CleanLines;
	for (FString L : Lines)
	{
		L.TrimStartAndEndInline();
		if (!L.IsEmpty()) CleanLines.Add(L);
	}

	const int32 MaxLinesSafe = FMath::Max(1, MaxReplyLines);
	if (CleanLines.Num() > MaxLinesSafe)
	{
		CleanLines.SetNum(MaxLinesSafe);
	}

	FString Out;
	for (int32 i = 0; i < CleanLines.Num(); ++i)
	{
		Out += CleanLines[i];
		if (i < CleanLines.Num() - 1) Out += TEXT("\n");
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
	Signals->SetAITalkingRuntime(true, AIEnergyDuringStream);

	if (StreamIndex >= FullReply.Len())
	{
		StopStreaming();
		TypedUI->SetHeadBubbleText(Partial, true, AIAutoHideSeconds);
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
			[this]() { SetAISpeaking(false); },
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

	if (bOn) Signals->SetAITalkingRuntime(true, AIEnergyDuringStream);
	else     Signals->SetAITalkingRuntime(false, 0.f);
}

bool UCompanionConvFlowComponent::TryParseGesturePickJson(const FString& In, FName& OutTag, float& OutStrength)
{
	OutTag = NAME_None;
	OutStrength = 0.f;

	FString S = In;
	S.TrimStartAndEndInline();

	if (!S.StartsWith(TEXT("{"))) return false;

	TSharedPtr<FJsonObject> Obj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(S);

	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		return false;
	}

	FString TagStr;
	Obj->TryGetStringField(TEXT("tag"), TagStr);

	double Strength = 0.0;
	Obj->TryGetNumberField(TEXT("strength"), Strength);

	TagStr.TrimStartAndEndInline();
	OutTag = FName(*TagStr);
	OutStrength = FMath::Clamp((float)Strength, 0.f, 1.f);

	return !OutTag.IsNone();
}
