#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Http.h"
#include "CompanionAIClientComponent.generated.h"

class UCompanionActionLibrary;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIReplyEvent, const FString&, ReplyText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIErrorEvent, const FString&, ErrorText);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAIGesturePickEvent, const FString&, GestureJsonText);

UENUM()
enum class ECompanionAIRequestKind : uint8
{
	ReplyText,
	GesturePick
};

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UCompanionAIClientComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCompanionAIClientComponent();

	UFUNCTION(BlueprintCallable, Category = "AI")
	void SendTextToAI(const FString& UserText);

	// ✅ NEW: call after you have the final reply text
	UFUNCTION(BlueprintCallable, Category = "AI")
	void SendGesturePickToAI(const FString& UserText, const FString& AssistantReplyText);

	UFUNCTION(BlueprintCallable, Category = "AI")
	void CancelCurrentRequest();

	UFUNCTION(BlueprintCallable, Category = "AI")
	void SetRecentGestureSummary(const FString& Summary) { RecentGestureSummary = Summary; }

public:
	UPROPERTY(BlueprintAssignable) FAIReplyEvent OnAIReply;
	UPROPERTY(BlueprintAssignable) FAIErrorEvent OnAIError;
	UPROPERTY(BlueprintAssignable) FAIGesturePickEvent OnAIGesturePick;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Endpoint")
	FString ChatEndpoint;

	// If you want extra prompt text inserted into the outgoing "text" field
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Prompt")
	bool bUseSystemPrompt = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Prompt")
	bool bWrapAsChatFormat = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Prompt")
	FString BaseSystemPrompt;

	// ✅ If enabled, gesture call includes DA catalog
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Actions")
	bool bIncludeActionCatalog = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Actions")
	TObjectPtr<UCompanionActionLibrary> ActionLibrary = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	bool bDebugPrintToScreen = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Debug")
	float DebugScreenSeconds = 4.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AI|Networking")
	float RequestTimeoutSeconds = 30.0f;

private:
	void SendInternal(const FString& FinalText, const FString& Mode, ECompanionAIRequestKind Kind);
	void HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	bool ExtractReplyTextFromJson(const FString& JsonString, FString& OutReply, FString& OutError);

	FString BuildReplyPayloadText(const FString& UserText) const;
	FString BuildGesturePayloadText(const FString& UserText, const FString& AssistantReplyText) const;

private:
	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;
	void* LastCancelledRequestRaw = nullptr;
	bool bRequestInFlight = false;

	ECompanionAIRequestKind CurrentKind = ECompanionAIRequestKind::ReplyText;

	UPROPERTY(Transient)
	FString RecentGestureSummary;
};
