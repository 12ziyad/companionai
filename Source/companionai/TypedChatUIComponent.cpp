#include "TypedChatUIComponent.h"

#include "Blueprint/UserWidget.h"
#include "Components/WidgetComponent.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "GameFramework/PlayerController.h"

UTypedChatUIComponent::UTypedChatUIComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UTypedChatUIComponent::BeginPlay()
{
	Super::BeginPlay();

	CacheHeadBubbleComponent();

	// Must be set in Blueprint
	if (!TypedInputWidgetClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[TypedChatUI] TypedInputWidgetClass NOT set. Set it to WBP_TypedInputBar in the component details."));
		return;
	}

	UWorld* World = GetWorld();
	if (!World) return;

	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC) return;

	// Create widget + add to viewport
	TypedInputWidget = CreateWidget<UUserWidget>(PC, TypedInputWidgetClass);
	if (!TypedInputWidget) return;

	TypedInputWidget->AddToViewport(WidgetZOrder);

	// Grab widgets by name
	InputText = Cast<UEditableTextBox>(TypedInputWidget->GetWidgetFromName(InputTextWidgetName));
	SendButton = Cast<UButton>(TypedInputWidget->GetWidgetFromName(SendButtonWidgetName));

	// extra fallbacks in case you rename later
	if (!InputText)
	{
		InputText = Cast<UEditableTextBox>(TypedInputWidget->GetWidgetFromName(TEXT("Inputtext")));
		InputText = InputText ? InputText : Cast<UEditableTextBox>(TypedInputWidget->GetWidgetFromName(TEXT("Input")));
	}

	if (!SendButton)
	{
		SendButton = Cast<UButton>(TypedInputWidget->GetWidgetFromName(TEXT("SendButton")));
		SendButton = SendButton ? SendButton : Cast<UButton>(TypedInputWidget->GetWidgetFromName(TEXT("Send")));
	}

	if (!InputText)
	{
		UE_LOG(LogTemp, Error, TEXT("[TypedChatUI] Could not find EditableTextBox named: %s"), *InputTextWidgetName.ToString());
		return;
	}

	// Bind events
	InputText->OnTextCommitted.AddDynamic(this, &UTypedChatUIComponent::OnTextCommitted);

	if (SendButton)
	{
		SendButton->OnClicked.AddDynamic(this, &UTypedChatUIComponent::OnSendClicked);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[TypedChatUI] Send button not found (name: %s). Enter key will still work."), *SendButtonWidgetName.ToString());
	}

	// ✅ IMPORTANT FOR MOBILE KEYBOARD / TOUCH
	PC->bShowMouseCursor = true;
	PC->bEnableClickEvents = true;
	PC->bEnableTouchEvents = true;

	// ✅ Put in Game + UI mode
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);

	// Focus target widget
	Mode.SetWidgetToFocus(InputText->TakeWidget());
	PC->SetInputMode(Mode);

	// Delay focus (Android sometimes needs tiny delay)
	World->GetTimerManager().SetTimer(
		FocusDelayTimer,
		this,
		&UTypedChatUIComponent::FocusInput,
		0.05f,
		false
	);
}

void UTypedChatUIComponent::FocusInput()
{
	if (!InputText) return;

	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (PC)
	{
		InputText->SetUserFocus(PC);
	}
	InputText->SetKeyboardFocus();
}

void UTypedChatUIComponent::CacheHeadBubbleComponent()
{
	HeadBubbleComp = nullptr;
	if (!GetOwner()) return;

	TArray<UWidgetComponent*> WidgetComps;
	GetOwner()->GetComponents<UWidgetComponent>(WidgetComps);

	for (UWidgetComponent* WC : WidgetComps)
	{
		if (!WC) continue;

		// Name contains "WC_HeadBubble"
		if (WC->GetName().Contains(HeadBubbleComponentName.ToString()))
		{
			HeadBubbleComp = WC;
			break;
		}
	}

	if (HeadBubbleComp)
	{
		HeadBubbleComp->SetVisibility(false, true);
	}
}

void UTypedChatUIComponent::OnSendClicked()
{
	if (!InputText) return;
	SubmitText(InputText->GetText().ToString());
}

void UTypedChatUIComponent::OnTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	// Enter pressed
	if (CommitMethod != ETextCommit::OnEnter) return;
	SubmitText(Text.ToString());
}

void UTypedChatUIComponent::SubmitText(const FString& Msg)
{
	FString Clean = Msg;
	Clean.TrimStartAndEndInline();
	if (Clean.IsEmpty()) return;

	// Clear input & keep focus
	if (InputText)
	{
		InputText->SetText(FText::GetEmpty());
		FocusInput();
	}

	// Show user msg on bubble (original behavior)
	ShowHeadBubble(Clean);

	// ✅ NEW: notify Flow/AI system
	OnTypedMessageSubmitted.Broadcast(Clean);
}

void UTypedChatUIComponent::ShowHeadBubble(const FString& Msg)
{
	if (!HeadBubbleComp) CacheHeadBubbleComponent();
	if (!HeadBubbleComp) return;

	UUserWidget* BubbleWidget = Cast<UUserWidget>(HeadBubbleComp->GetUserWidgetObject());
	if (!BubbleWidget) return;

	UTextBlock* BubbleText = Cast<UTextBlock>(BubbleWidget->GetWidgetFromName(BubbleTextWidgetName));
	if (!BubbleText) return;

	BubbleText->SetText(FText::FromString(Msg));
	HeadBubbleComp->SetVisibility(true, true);

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BubbleHideTimer);
		World->GetTimerManager().SetTimer(
			BubbleHideTimer,
			this,
			&UTypedChatUIComponent::HideHeadBubble,
			BubbleAutoHideSeconds,
			false
		);
	}
}

void UTypedChatUIComponent::HideHeadBubble()
{
	if (HeadBubbleComp)
	{
		HeadBubbleComp->SetVisibility(false, true);
	}
}

void UTypedChatUIComponent::SetHeadBubbleVisible(bool bVisible)
{
	if (!HeadBubbleComp) CacheHeadBubbleComponent();
	if (!HeadBubbleComp) return;

	HeadBubbleComp->SetVisibility(bVisible, true);

	if (!bVisible)
	{
		if (UWorld* World = GetWorld())
		{
			World->GetTimerManager().ClearTimer(BubbleHideTimer);
		}
	}
}

void UTypedChatUIComponent::SetHeadBubbleText(const FString& Msg, bool bRestartAutoHideTimer, float AutoHideOverrideSeconds)
{
	if (!HeadBubbleComp) CacheHeadBubbleComponent();
	if (!HeadBubbleComp) return;

	UUserWidget* BubbleWidget = Cast<UUserWidget>(HeadBubbleComp->GetUserWidgetObject());
	if (!BubbleWidget) return;

	UTextBlock* BubbleText = Cast<UTextBlock>(BubbleWidget->GetWidgetFromName(BubbleTextWidgetName));
	if (!BubbleText) return;

	BubbleText->SetText(FText::FromString(Msg));
	HeadBubbleComp->SetVisibility(true, true);

	if (!bRestartAutoHideTimer)
	{
		return; // streaming updates call this repeatedly without timer resets
	}

	const float HideAfter = (AutoHideOverrideSeconds > 0.f) ? AutoHideOverrideSeconds : BubbleAutoHideSeconds;

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(BubbleHideTimer);
		World->GetTimerManager().SetTimer(
			BubbleHideTimer,
			this,
			&UTypedChatUIComponent::HideHeadBubble,
			HideAfter,
			false
		);
	}
}
