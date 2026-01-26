#include "CompanionAIClientComponent.h"

#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"

#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

UCompanionAIClientComponent::UCompanionAIClientComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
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

	// Build JSON body: { "text": "..." }
	TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("text"), Clean);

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
		// ✅ Track the exact request object being cancelled (raw address is reliable)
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
