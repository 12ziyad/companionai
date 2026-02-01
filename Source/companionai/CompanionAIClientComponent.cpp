// CompanionAIClientComponent.cpp (FULL FILE)

#include "CompanionAIClientComponent.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "Engine/Engine.h" // GEngine on-screen debug
#include "Misc/OutputDeviceNull.h"

DEFINE_LOG_CATEGORY_STATIC(LogCompanionAI, Log, All);

UCompanionAIClientComponent::UCompanionAIClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// ✅ Default persona prompt (JSON envelope ONLY)
	SystemPrompt =
		TEXT("You are a real human-like companion.\n")
		TEXT("Return ONLY ONE JSON object. No markdown. No extra text. No code fences.\n")
		TEXT("You MUST follow this schema exactly:\n")
		TEXT("{\n")
		TEXT("  \"displayText\": \"string (max 4 lines)\",\n")
		TEXT("  \"intent\": \"greet|bye|agree|disagree|confused|excited|sad|funny|thanks|apology|question|none\",\n")
		TEXT("  \"emotion\": \"neutral|happy|calm|shy|sad|angry|surprised|playful\",\n")
		TEXT("  \"intensity\": 0.0,\n")
		TEXT("  \"actions\": [ { \"tag\": \"WaveSmall|TalkLoop_Generic|Laugh|Cry|Angry|PointRight\", \"strength\": 0.0 } ]\n")
		TEXT("}\n")
		TEXT("Rules:\n")
		TEXT("- Always include intent.\n")
		TEXT("- If the user greets in any way -> intent=greet and include actions with tag WaveSmall.\n")
		TEXT("- If the user says bye in any way -> intent=bye and include actions with tag WaveSmall.\n")
		TEXT("- Keep actions minimal (0-2).\n");
}

void UCompanionAIClientComponent::SendTextToAI(const FString& UserText)
{
	FString Clean = UserText;
	Clean.TrimStartAndEndInline();

	if (Clean.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("Empty text. Nothing to send."));
		return;
	}

	// ✅ Human wins: cancel any older request
	CancelCurrentRequest();

	if (ChatEndpoint.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("ChatEndpoint is empty."));
		return;
	}

	// ==========================
	// Build FINAL text payload
	// ==========================
	FString FinalText = Clean;

	if (bUseSystemPrompt)
	{
		const FString P = SystemPrompt;

		if (bWrapAsChatFormat)
		{
			// Chat-style wrapper
			FinalText =
				FString::Printf(
					TEXT("SYSTEM:\n%s\n\nUSER:\n%s\n\nASSISTANT:"),
					*P,
					*Clean
				);
		}
		else
		{
			// Simple prepend
			FinalText =
				FString::Printf(
					TEXT("%s\n\nUser: %s\nCompanion:"),
					*P,
					*Clean
				);
		}
	}

	// ✅ Debug prints (on-screen + log)
	UE_LOG(LogCompanionAI, Log, TEXT("SendTextToAI: UsePrompt=%d Wrap=%d"),
		bUseSystemPrompt ? 1 : 0,
		bWrapAsChatFormat ? 1 : 0);

	UE_LOG(LogCompanionAI, Log, TEXT("FinalText preview: %s"), *FinalText.Left(200));

	if (bDebugPrintToScreen && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			DebugScreenSeconds,
			FColor::Cyan,
			FString::Printf(TEXT("AI SEND ✅ Prompt=%s Wrap=%s"),
				bUseSystemPrompt ? TEXT("ON") : TEXT("OFF"),
				bWrapAsChatFormat ? TEXT("ON") : TEXT("OFF"))
		);

		GEngine->AddOnScreenDebugMessage(
			-1,
			DebugScreenSeconds,
			FColor::Yellow,
			FString::Printf(TEXT("Payload preview: %s"), *FinalText.Left(120))
		);
	}

	// Build JSON body: { "text": "..." }
	TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("text"), FinalText);

	FString Body;
	{
		TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
		FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
	}

	// Create request
	FHttpModule& Http = FHttpModule::Get();
	TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Req = Http.CreateRequest();
	ActiveRequest = Req;

	Req->SetURL(ChatEndpoint);
	Req->SetVerb(TEXT("POST"));
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Req->SetContentAsString(Body);

	Req->OnProcessRequestComplete().BindUObject(this, &UCompanionAIClientComponent::HandleResponse);
	Req->SetTimeout(RequestTimeoutSeconds);

	bRequestInFlight = true;

	const bool bStarted = Req->ProcessRequest();
	if (!bStarted)
	{
		bRequestInFlight = false;
		ActiveRequest.Reset();
		OnAIError.Broadcast(TEXT("Failed to start HTTP request."));
	}
}

void UCompanionAIClientComponent::CancelCurrentRequest()
{
	if (ActiveRequest.IsValid())
	{
		// Track cancelled request so callback can be ignored safely
		LastCancelledRequestRaw = ActiveRequest.Get();

		ActiveRequest->CancelRequest();
		ActiveRequest.Reset();
	}

	bRequestInFlight = false;
}

void UCompanionAIClientComponent::HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	// ✅ If this callback belongs to the cancelled request, ignore silently
	if (LastCancelledRequestRaw != nullptr && Request.Get() == LastCancelledRequestRaw)
	{
		LastCancelledRequestRaw = nullptr;
		return;
	}

	bRequestInFlight = false;
	ActiveRequest.Reset();

	if (!bWasSuccessful || !Response.IsValid())
	{
		OnAIError.Broadcast(TEXT("Request failed (no response). Check internet / endpoint / SSL."));
		return;
	}

	const int32 Code = Response->GetResponseCode();
	const FString RespStr = Response->GetContentAsString();

	UE_LOG(LogCompanionAI, Log, TEXT("HTTP Code=%d Resp(first 200)=%s"), Code, *RespStr.Left(200));

	if (Code < 200 || Code >= 300)
	{
		const FString Err = FString::Printf(TEXT("HTTP %d: %s"), Code, *RespStr);
		OnAIError.Broadcast(Err);
		return;
	}

	FString Reply;
	FString JsonErr;
	if (!ExtractReplyTextFromJson(RespStr, Reply, JsonErr))
	{
		const FString Err = FString::Printf(TEXT("JSON parse failed: %s | Raw: %s"), *JsonErr, *RespStr);
		OnAIError.Broadcast(Err);
		return;
	}

	Reply.TrimStartAndEndInline();
	if (Reply.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("AI replyText was empty."));
		return;
	}

	// ✅ Extra debug
	if (bDebugPrintToScreen && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			DebugScreenSeconds,
			FColor::Green,
			FString::Printf(TEXT("AI REPLY ✅ %s"), *Reply.Left(80))
		);
	}

	OnAIReply.Broadcast(Reply);
}

bool UCompanionAIClientComponent::ExtractReplyTextFromJson(const FString& JsonString, FString& OutReply, FString& OutError)
{
	OutReply = TEXT("");
	OutError = TEXT("");

	TSharedPtr<FJsonObject> Obj;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

	if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
	{
		OutError = TEXT("Invalid JSON");
		return false;
	}

	// expected: { "replyText": "..." }
	if (!Obj->TryGetStringField(TEXT("replyText"), OutReply))
	{
		FString WorkerError;
		if (Obj->TryGetStringField(TEXT("error"), WorkerError))
		{
			OutError = FString::Printf(TEXT("Worker error: %s"), *WorkerError);
		}
		else
		{
			OutError = TEXT("Missing 'replyText' field");
		}
		return false;
	}

	return true;
}
