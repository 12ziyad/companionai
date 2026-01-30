#include "CompanionAIClientComponent.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "Engine/Engine.h"          // GEngine (on-screen debug)
#include "Misc/DateTime.h"
#include "Misc/OutputDeviceNull.h"

DEFINE_LOG_CATEGORY_STATIC(LogCompanionAI, Log, All);

UCompanionAIClientComponent::UCompanionAIClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// ✅ Default persona (edit anytime in BP details)
	SystemPrompt =
		TEXT("You are a cute, affectionate companion who feels alive.\n")
		TEXT("You are NOT an assistant and you do NOT help with coding/tasks.\n")
		TEXT("Keep replies short (max 4 lines). Natural, warm, human.\n")
		TEXT("No long paragraphs. No bullet points. No lectures.\n")
		TEXT("If user says hi/bye, respond like a real person would.\n");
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
			// "Chat-style" wrapper (often works better with worker/model)
			FinalText =
				FString::Printf(
					TEXT("SYSTEM:\n%s\n\nUSER:\n%s\n\nASSISTANT:"),
					*P,
					*Clean
				);
		}
		else
		{
			// Simple prepend into single text
			FinalText =
				FString::Printf(
					TEXT("%s\n\nUser: %s\nCompanion:"),
					*P,
					*Clean
				);
		}
	}

	// ✅ Debug prints (on-screen + log)
	UE_LOG(LogCompanionAI, Log, TEXT("SendTextToAI: UsePrompt=%d Wrap=%d"), bUseSystemPrompt ? 1 : 0, bWrapAsChatFormat ? 1 : 0);
	UE_LOG(LogCompanionAI, Log, TEXT("FinalText (first 200 chars): %s"), *FinalText.Left(200));

	if (bDebugPrintToScreen && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1,
			DebugScreenSeconds,
			FColor::Cyan,
			FString::Printf(TEXT("AI SEND ✅ Prompt=%s  Wrap=%s"),
				bUseSystemPrompt ? TEXT("ON") : TEXT("OFF"),
				bWrapAsChatFormat ? TEXT("ON") : TEXT("OFF"))
		);

		GEngine->AddOnScreenDebugMessage(
			-1,
			DebugScreenSeconds,
			FColor::Yellow,
			FString::Printf(TEXT("FinalText preview: %s"), *FinalText.Left(120))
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
