// CompanionConvFlowComponent.cpp (FULL FILE)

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

	// interruption rule: new human input cancels everything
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

	FAIIntentEnvelope Env;
	FString DisplayFallback;
	if (!TryParseEnvelope(ReplyText, Env, DisplayFallback))
	{
		Env.DisplayText = DisplayFallback.IsEmpty() ? ReplyText : DisplayFallback;
		Env.Intent = ECompanionIntent::None;
		Env.Emotion = ECompanionEmotion::Neutral;
		Env.Intensity = 0.5f;
	}

	// enforce UI rules
	Env.DisplayText = EnforceReplyRules(Env.DisplayText);
	LastEnvelope = Env;

	// ✅ IMPORTANT FIX:
	// Start streaming FIRST -> this sets Signals->bAITalking=true
	// Then request actions -> so Group becomes Speaking immediately
	StartStreaming(Env.DisplayText);

	if (GoldenDirector)
	{
		GoldenDirector->RequestActionsFromAI(Env);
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
		if (!L.IsEmpty())
		{
			CleanLines.Add(L);
		}
	}

	const int32 MaxLines = FMath::Max(1, MaxReplyLines);
	if (CleanLines.Num() > MaxLines)
	{
		CleanLines.SetNum(MaxLines);
	}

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

// ===============================
// JSON Envelope Parsing
// ===============================

ECompanionIntent UCompanionConvFlowComponent::ParseIntent(const FString& S)
{
	const FString L = S.ToLower();

	if (L == "greet") return ECompanionIntent::Greet;
	if (L == "bye") return ECompanionIntent::Bye;
	if (L == "agree") return ECompanionIntent::Agree;
	if (L == "disagree") return ECompanionIntent::Disagree;
	if (L == "confused") return ECompanionIntent::Confused;
	if (L == "excited") return ECompanionIntent::Excited;
	if (L == "sad") return ECompanionIntent::Sad;
	if (L == "funny") return ECompanionIntent::Funny;
	if (L == "thanks") return ECompanionIntent::Thanks;
	if (L == "apology") return ECompanionIntent::Apology;
	if (L == "question") return ECompanionIntent::Question;

	return ECompanionIntent::None;
}

ECompanionEmotion UCompanionConvFlowComponent::ParseEmotion(const FString& S)
{
	const FString L = S.ToLower();

	if (L == "happy") return ECompanionEmotion::Happy;
	if (L == "calm") return ECompanionEmotion::Calm;
	if (L == "shy") return ECompanionEmotion::Shy;
	if (L == "sad") return ECompanionEmotion::Sad;
	if (L == "angry") return ECompanionEmotion::Angry;
	if (L == "surprised") return ECompanionEmotion::Surprised;
	if (L == "playful") return ECompanionEmotion::Playful;

	return ECompanionEmotion::Neutral;
}

bool UCompanionConvFlowComponent::TryParseEnvelope(const FString& InText, FAIIntentEnvelope& OutEnv, FString& OutDisplayTextFallback)
{
	OutEnv = FAIIntentEnvelope();
	OutDisplayTextFallback = InText;

	FString S = InText;
	S.TrimStartAndEndInline();

	// Must look like JSON
	if (!S.StartsWith(TEXT("{")))
	{
		return false;
	}

	TSharedPtr<FJsonObject> Obj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(S);

	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		return false;
	}

	FString DisplayText;
	Obj->TryGetStringField(TEXT("displayText"), DisplayText);

	FString IntentStr;
	Obj->TryGetStringField(TEXT("intent"), IntentStr);

	FString EmotionStr;
	Obj->TryGetStringField(TEXT("emotion"), EmotionStr);

	double Intensity = 0.5;
	Obj->TryGetNumberField(TEXT("intensity"), Intensity);

	OutEnv.DisplayText = DisplayText;
	OutEnv.Intent = ParseIntent(IntentStr);
	OutEnv.Emotion = ParseEmotion(EmotionStr);
	OutEnv.Intensity = FMath::Clamp((float)Intensity, 0.f, 1.f);

	// actions
	const TArray<TSharedPtr<FJsonValue>>* ActionsArr = nullptr;
	if (Obj->TryGetArrayField(TEXT("actions"), ActionsArr) && ActionsArr)
	{
		for (const TSharedPtr<FJsonValue>& V : *ActionsArr)
		{
			if (!V.IsValid()) continue;
			const TSharedPtr<FJsonObject> A = V->AsObject();
			if (!A.IsValid()) continue;

			FString TagStr;
			A->TryGetStringField(TEXT("tag"), TagStr);

			double Strength = 1.0;
			A->TryGetNumberField(TEXT("strength"), Strength);

			FAIActionCommand Cmd;
			Cmd.Tag = FName(*TagStr);
			Cmd.Strength = FMath::Clamp((float)Strength, 0.f, 1.f);

			if (!Cmd.Tag.IsNone())
			{
				OutEnv.Actions.Add(Cmd);
			}
		}
	}

	// If displayText missing, fallback to original
	if (OutEnv.DisplayText.TrimStartAndEnd().IsEmpty())
	{
		OutEnv.DisplayText = OutDisplayTextFallback;
	}

	return true;
}
