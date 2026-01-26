#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TypedChatUIComponent.generated.h"

class UUserWidget;
class UEditableTextBox;
class UButton;
class UTextBlock;
class UWidgetComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTypedMessageSubmitted, const FString&, Message);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class COMPANIONAI_API UTypedChatUIComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTypedChatUIComponent();

protected:
	virtual void BeginPlay() override;

public:
	// =========================
	// SETTINGS (set in Blueprint)
	// =========================

	// Set this in BP to: WBP_TypedInputBar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|UI")
	TSubclassOf<UUserWidget> TypedInputWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|UI")
	int32 WidgetZOrder = 50;

	// Names inside WBP_TypedInputBar
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|UI")
	FName InputTextWidgetName = TEXT("InputText");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|UI")
	FName SendButtonWidgetName = TEXT("Sendbutton"); // your project uses Sendbutton

	// Widget component name on character
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|Bubble")
	FName HeadBubbleComponentName = TEXT("WC_HeadBubble");

	// TextBlock name inside WBP_HeadBubble
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|Bubble")
	FName BubbleTextWidgetName = TEXT("BubbleText");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "TypedChat|Bubble")
	float BubbleAutoHideSeconds = 3.0f;

	// ✅ NEW: conversation flow listens to this
	UPROPERTY(BlueprintAssignable, Category = "TypedChat|Events")
	FTypedMessageSubmitted OnTypedMessageSubmitted;

	// ✅ NEW: allow other components (Flow) to drive bubble
	UFUNCTION(BlueprintCallable, Category = "TypedChat|Bubble")
	void SetHeadBubbleText(const FString& Msg, bool bRestartAutoHideTimer = true, float AutoHideOverrideSeconds = -1.0f);

	UFUNCTION(BlueprintCallable, Category = "TypedChat|Bubble")
	void SetHeadBubbleVisible(bool bVisible);

private:
	// runtime references
	UPROPERTY()
	UUserWidget* TypedInputWidget = nullptr;

	UPROPERTY()
	UEditableTextBox* InputText = nullptr;

	UPROPERTY()
	UButton* SendButton = nullptr;

	UPROPERTY()
	UWidgetComponent* HeadBubbleComp = nullptr;

	FTimerHandle BubbleHideTimer;
	FTimerHandle FocusDelayTimer;

private:
	void CacheHeadBubbleComponent();

	UFUNCTION()
	void OnSendClicked();

	UFUNCTION()
	void OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

	void SubmitText(const FString& Msg);

	// internal helpers (still used by your original code)
	void ShowHeadBubble(const FString& Msg);

	UFUNCTION()
	void HideHeadBubble();

	void FocusInput();
};
