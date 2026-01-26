#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/IHttpRequest.h"
#include "CompanionAIClientComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIReplyReceived, const FString&, ReplyText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIReplyError, const FString&, ErrorMessage);

/**
 * Pure networking component:
 * Unreal -> Cloudflare Worker (/chat) -> returns { replyText: "..." }
 * No UI, no animation. Just fetch reply.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UCompanionAIClientComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCompanionAIClientComponent();

	// === Config ===
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Endpoint")
	FString ChatEndpoint = TEXT("https://companionai-proxy.gpmai.workers.dev/chat");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Endpoint")
	float RequestTimeoutSeconds = 30.0f;

	// === State ===
	UPROPERTY(BlueprintReadOnly, Category = "AI|State")
	bool bRequestInFlight = false;

	// === Events ===
	UPROPERTY(BlueprintAssignable, Category = "AI|Events")
	FAIReplyReceived OnAIReply;

	UPROPERTY(BlueprintAssignable, Category = "AI|Events")
	FAIReplyError OnAIError;

	// === API ===
	UFUNCTION(BlueprintCallable, Category = "AI")
	void SendTextToAI(const FString& UserText);

	UFUNCTION(BlueprintCallable, Category = "AI")
	void CancelCurrentRequest();

private:
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;

	// ✅ IMPORTANT: raw pointer tracking for cancelled request
	void* LastCancelledRequestRaw = nullptr;

	void HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	static bool ExtractReplyTextFromJson(const FString& JsonString, FString& OutReply, FString& OutError);
};
