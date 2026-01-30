#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Interfaces/IHttpRequest.h"
#include "CompanionAIClientComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIReplyReceived, const FString&, ReplyText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIReplyError, const FString&, ErrorMessage);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UCompanionAIClientComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCompanionAIClientComponent();

	// === Endpoint ===
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Endpoint")
	FString ChatEndpoint = TEXT("https://companionai-proxy.gpmai.workers.dev/chat");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Endpoint")
	float RequestTimeoutSeconds = 30.0f;

	// === System Prompt / Persona ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Persona")
	bool bUseSystemPrompt = true;

	// If true: "SYSTEM: ... USER: ... ASSISTANT:" format
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Persona")
	bool bWrapAsChatFormat = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Persona", meta = (MultiLine = "true"))
	FString SystemPrompt;

	// === Debug ===
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	bool bDebugPrintToScreen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	float DebugScreenSeconds = 3.0f;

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
	void* LastCancelledRequestRaw = nullptr;

	void HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);

	static bool ExtractReplyTextFromJson(const FString& JsonString, FString& OutReply, FString& OutError);
};
