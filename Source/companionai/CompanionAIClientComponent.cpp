#include "CompanionAIClientComponent.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

#include "Engine/Engine.h"
#include "CompanionActionLibrary.h"

DEFINE_LOG_CATEGORY_STATIC(LogCompanionAI, Log, All);

UCompanionAIClientComponent::UCompanionAIClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	// Optional extra prompt injected into the "text" payload (worker already has its own system prompt)
	BaseSystemPrompt =
		TEXT("You are a cute, alive companion. Reply short (1-2 sentences).");

	bUseSystemPrompt = false;
	bWrapAsChatFormat = false;
	bIncludeActionCatalog = true;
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

	SendInternal(BuildReplyPayloadText(Clean), TEXT("reply"), ECompanionAIRequestKind::ReplyText);
}

void UCompanionAIClientComponent::SendGesturePickToAI(const FString& UserText, const FString& AssistantReplyText)
{
	FString U = UserText; U.TrimStartAndEndInline();
	FString A = AssistantReplyText; A.TrimStartAndEndInline();

	if (U.IsEmpty() || A.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("GesturePick: missing user or assistant text."));
		return;
	}

	SendInternal(BuildGesturePayloadText(U, A), TEXT("gesture"), ECompanionAIRequestKind::GesturePick);
}

void UCompanionAIClientComponent::SendInternal(const FString& FinalText, const FString& Mode, ECompanionAIRequestKind Kind)
{
	CancelCurrentRequest();

	if (ChatEndpoint.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("ChatEndpoint is empty."));
		return;
	}

	CurrentKind = Kind;

	// Build JSON body: { "text": "...", "mode": "reply|gesture" }
	TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("text"), FinalText);
	Root->SetStringField(TEXT("mode"), Mode);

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

	if (bDebugPrintToScreen && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(
			-1, DebugScreenSeconds, FColor::Cyan,
			FString::Printf(TEXT("AI SEND ✅ mode=%s"), *Mode)
		);
	}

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
	if (LastCancelledRequestRaw != nullptr && Request.Get() == LastCancelledRequestRaw)
	{
		LastCancelledRequestRaw = nullptr;
		return;
	}

	bRequestInFlight = false;
	ActiveRequest.Reset();

	if (!bWasSuccessful || !Response.IsValid())
	{
		OnAIError.Broadcast(TEXT("Request failed (no response). Check internet/endpoint."));
		return;
	}

	const int32 Code = Response->GetResponseCode();
	const FString RespStr = Response->GetContentAsString();

	UE_LOG(LogCompanionAI, Log, TEXT("HTTP Code=%d Resp(first200)=%s"), Code, *RespStr.Left(200));

	if (Code < 200 || Code >= 300)
	{
		OnAIError.Broadcast(FString::Printf(TEXT("HTTP %d: %s"), Code, *RespStr));
		return;
	}

	FString Reply, JsonErr;
	if (!ExtractReplyTextFromJson(RespStr, Reply, JsonErr))
	{
		OnAIError.Broadcast(FString::Printf(TEXT("JSON parse failed: %s | Raw: %s"), *JsonErr, *RespStr.Left(400)));
		return;
	}

	Reply.TrimStartAndEndInline();
	if (Reply.IsEmpty())
	{
		OnAIError.Broadcast(TEXT("AI replyText was empty."));
		return;
	}

	if (bDebugPrintToScreen && GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, DebugScreenSeconds, FColor::Green, FString::Printf(TEXT("AI REPLY ✅ %s"), *Reply.Left(80)));
	}

	// Route by request kind
	if (CurrentKind == ECompanionAIRequestKind::GesturePick)
	{
		OnAIGesturePick.Broadcast(Reply);
	}
	else
	{
		OnAIReply.Broadcast(Reply);
	}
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

FString UCompanionAIClientComponent::BuildReplyPayloadText(const FString& UserText) const
{
	if (!bUseSystemPrompt || BaseSystemPrompt.TrimStartAndEnd().IsEmpty())
	{
		return UserText;
	}

	if (bWrapAsChatFormat)
	{
		return FString::Printf(TEXT("SYSTEM:\n%s\n\nUSER:\n%s\n\nASSISTANT:"), *BaseSystemPrompt, *UserText);
	}

	return FString::Printf(TEXT("%s\n\nUser: %s\nCompanion:"), *BaseSystemPrompt, *UserText);
}

FString UCompanionAIClientComponent::BuildGesturePayloadText(const FString& UserText, const FString& AssistantReplyText) const
{
	FString Catalog;
	if (bIncludeActionCatalog && ActionLibrary)
	{
		Catalog = ActionLibrary->BuildActionCatalogText();
	}

	FString Recent = RecentGestureSummary;
	if (Recent.IsEmpty())
	{
		Recent = TEXT("(none)");
	}

	// Strong, explicit constraints for gesture selection
	FString Prompt;
	Prompt += TEXT("You are selecting ONE body gesture for a virtual companion.\n");
	Prompt += TEXT("Decide based on meaning, not single words like \"hey\" inside a sentence.\n");
	Prompt += TEXT("Follow AvoidWhen strictly. Prefer None over a wrong gesture.\n");
	Prompt += TEXT("Output ONLY valid JSON: {\"tag\":\"<Tag or None>\",\"strength\":0.0}\n\n");

	Prompt += TEXT("RECENT_GESTURE_HINT:\n");
	Prompt += Recent;
	Prompt += TEXT("\n\n");

	Prompt += TEXT("USER_MESSAGE:\n");
	Prompt += UserText;
	Prompt += TEXT("\n\nASSISTANT_REPLY:\n");
	Prompt += AssistantReplyText;
	Prompt += TEXT("\n\n");

	if (!Catalog.IsEmpty())
	{
		Prompt += Catalog;
		Prompt += TEXT("\n");
	}

	Prompt += TEXT("Return JSON now.");

	// Hard cap (avoid enormous requests)
	const int32 MaxLen = 12000;
	if (Prompt.Len() > MaxLen)
	{
		Prompt.LeftInline(MaxLen);
	}

	return Prompt;
}
