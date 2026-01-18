#include "CompanionCharacterBase.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Components/InputComponent.h"
#include "InputCoreTypes.h"

// Your components
#include "RealtimeSignalsComponent.h"
#include "ConvBodyDirectorComponent.h"

static float Clamp01(float V)
{
	return FMath::Clamp(V, 0.0f, 1.0f);
}

ACompanionCharacterBase::ACompanionCharacterBase()
{
	PrimaryActorTick.bCanEverTick = true;
}

void ACompanionCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	CacheComponents();

	if (bAutoEnableSignalsDebugOverride)
	{
		EnsureSignalsDebugOverride();
		ApplyInitialDebugValues();
	}

	PushToast(TEXT("✅ C++ BeginPlay: CompanionCharacterBase is RUNNING"), 4.0f);

	// Input fallback (if not possessed)
	EnsureInputBound();

	// One-time help text
	PushToast(TEXT("Keys: T=UserTalk  G=AITalk  B=SpeakStyle(Talk/LowKey)  Y/H=UserEnergy  U/J=AIEnergy  V=Voice  N=Typed  R=Reset"), 7.0f);
}

void ACompanionCharacterBase::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	// If components got added later / hot reload
	if (!Signals || !BodyDirector)
	{
		CacheComponents();
		if (Signals && bAutoEnableSignalsDebugOverride)
		{
			EnsureSignalsDebugOverride();
		}
	}

	// Keep HUD visible
	if (bShowDebugHUD)
	{
		DrawDebugHUD();
	}
}

void ACompanionCharacterBase::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	BindDebugKeys(PlayerInputComponent);
}

void ACompanionCharacterBase::BindDebugKeys(UInputComponent* IC)
{
	if (!IC || bKeysBound) return;

	IC->BindKey(EKeys::T, IE_Pressed, this, &ACompanionCharacterBase::ToggleUserTalking);
	IC->BindKey(EKeys::G, IE_Pressed, this, &ACompanionCharacterBase::ToggleAITalking);

	IC->BindKey(EKeys::B, IE_Pressed, this, &ACompanionCharacterBase::CycleSpeakingStyle);

	IC->BindKey(EKeys::Y, IE_Pressed, this, &ACompanionCharacterBase::UserEnergyUp);
	IC->BindKey(EKeys::H, IE_Pressed, this, &ACompanionCharacterBase::UserEnergyDown);

	IC->BindKey(EKeys::U, IE_Pressed, this, &ACompanionCharacterBase::AIEnergyUp);
	IC->BindKey(EKeys::J, IE_Pressed, this, &ACompanionCharacterBase::AIEnergyDown);

	IC->BindKey(EKeys::V, IE_Pressed, this, &ACompanionCharacterBase::SetModeVoice);
	IC->BindKey(EKeys::N, IE_Pressed, this, &ACompanionCharacterBase::SetModeTyped);

	IC->BindKey(EKeys::R, IE_Pressed, this, &ACompanionCharacterBase::ResetSignals);

	bKeysBound = true;
	PushToast(TEXT("✅ Debug keys bound"), 2.0f);
}

void ACompanionCharacterBase::EnsureInputBound()
{
	// If pawn is possessed, SetupPlayerInputComponent is enough.
	// If NOT possessed, we enable input manually so keys still work for testing.
	if (bKeysBound) return;

	if (APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
	{
		EnableInput(PC);
		if (InputComponent)
		{
			BindDebugKeys(InputComponent);
		}
	}
}

void ACompanionCharacterBase::CacheComponents()
{
	if (!Signals)
	{
		Signals = FindComponentByClass<URealtimeSignalsComponent>();
	}
	if (!BodyDirector)
	{
		BodyDirector = FindComponentByClass<UConvBodyDirectorComponent>();
	}
}

void ACompanionCharacterBase::EnsureSignalsDebugOverride()
{
	if (!Signals) return;
	Signals->bDebugOverride = true;
}

void ACompanionCharacterBase::ApplyInitialDebugValues()
{
	if (!Signals) return;

	Signals->DebugUserTalking = bStartUserTalking;
	Signals->DebugUserEnergy = Clamp01(StartUserEnergy);

	Signals->DebugAITalking = bStartAITalking;
	Signals->DebugAIEnergy = Clamp01(StartAIEnergy);

	Signals->DebugMode = EInteractionMode::Voice;
	Signals->DebugSpeakingStyle = EDebugSpeakingStyle::Talk;
}

void ACompanionCharacterBase::ToggleUserTalking()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->ToggleDebugUserTalking();

	PushToast(FString::Printf(TEXT("UserTalking: %s"), Signals->DebugUserTalking ? TEXT("ON") : TEXT("OFF")));
}

void ACompanionCharacterBase::ToggleAITalking()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->ToggleDebugAITalking();

	PushToast(FString::Printf(TEXT("AITalking: %s"), Signals->DebugAITalking ? TEXT("ON") : TEXT("OFF")));
}

void ACompanionCharacterBase::CycleSpeakingStyle()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->CycleDebugSpeakingStyle();

	const TCHAR* StyleStr = (Signals->DebugSpeakingStyle == EDebugSpeakingStyle::LowKey) ? TEXT("LowKey") : TEXT("Talk");
	PushToast(FString::Printf(TEXT("SpeakingStyle: %s"), StyleStr));
}

void ACompanionCharacterBase::UserEnergyUp()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugUserEnergy = Clamp01(Signals->DebugUserEnergy + DebugEnergyStep);
	PushToast(FString::Printf(TEXT("UserEnergy: %.2f"), Signals->DebugUserEnergy));
}

void ACompanionCharacterBase::UserEnergyDown()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugUserEnergy = Clamp01(Signals->DebugUserEnergy - DebugEnergyStep);
	PushToast(FString::Printf(TEXT("UserEnergy: %.2f"), Signals->DebugUserEnergy));
}

void ACompanionCharacterBase::AIEnergyUp()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugAIEnergy = Clamp01(Signals->DebugAIEnergy + DebugEnergyStep);
	PushToast(FString::Printf(TEXT("AIEnergy: %.2f"), Signals->DebugAIEnergy));
}

void ACompanionCharacterBase::AIEnergyDown()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugAIEnergy = Clamp01(Signals->DebugAIEnergy - DebugEnergyStep);
	PushToast(FString::Printf(TEXT("AIEnergy: %.2f"), Signals->DebugAIEnergy));
}

void ACompanionCharacterBase::SetModeVoice()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugMode = EInteractionMode::Voice;
	PushToast(TEXT("Mode: Voice"));
}

void ACompanionCharacterBase::SetModeTyped()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugMode = EInteractionMode::Typed;
	PushToast(TEXT("Mode: Typed"));
}

void ACompanionCharacterBase::ResetSignals()
{
	if (!Signals) { PushToast(TEXT("❌ Signals NULL")); return; }
	EnsureSignalsDebugOverride();

	Signals->DebugUserTalking = false;
	Signals->DebugUserEnergy = 0.0f;

	Signals->DebugAITalking = false;
	Signals->DebugAIEnergy = 0.0f;

	Signals->DebugMode = EInteractionMode::Voice;
	Signals->DebugSpeakingStyle = EDebugSpeakingStyle::Talk;

	PushToast(TEXT("Signals reset ✅"));
}

void ACompanionCharacterBase::DrawDebugHUD()
{
	if (!GEngine) return;

	const bool bHasSignals = (Signals != nullptr);
	const bool bHasBody = (BodyDirector != nullptr);

	PushHUDLine(9200, FString::Printf(TEXT("Refs: Signals=%s  BodyDirector=%s"),
		bHasSignals ? TEXT("OK") : TEXT("NULL"),
		bHasBody ? TEXT("OK") : TEXT("NULL")));

	if (!Signals) return;

	PushHUDLine(9201, FString::Printf(TEXT("UserTalking=%d  UserEnergy=%.2f  (Debug: %d / %.2f)"),
		Signals->bUserTalking ? 1 : 0, Signals->UserEnergy,
		Signals->DebugUserTalking ? 1 : 0, Signals->DebugUserEnergy));

	PushHUDLine(9202, FString::Printf(TEXT("AITalking=%d  AIEnergy=%.2f  (Debug: %d / %.2f)"),
		Signals->bAITalking ? 1 : 0, Signals->AIEnergy,
		Signals->DebugAITalking ? 1 : 0, Signals->DebugAIEnergy));

	const TCHAR* ModeStr = (Signals->InteractionMode == EInteractionMode::Voice) ? TEXT("Voice") : TEXT("Typed");

	const TCHAR* StyleStr = (Signals->SpeakingStyle == EDebugSpeakingStyle::LowKey) ? TEXT("LowKey") : TEXT("Talk");

	PushHUDLine(9203, FString::Printf(TEXT("Mode=%s  Style=%s  DebugOverride=%d  KeysBound=%d"),
		ModeStr, StyleStr, Signals->bDebugOverride ? 1 : 0, bKeysBound ? 1 : 0));
}

void ACompanionCharacterBase::PushHUDLine(int32 Key, const FString& Msg) const
{
	if (!GEngine) return;

	// 0 seconds is fine ONLY because we refresh it every tick.
	GEngine->AddOnScreenDebugMessage(Key, 0.0f, FColor::Cyan, Msg);
}

void ACompanionCharacterBase::PushToast(const FString& Msg, float Seconds) const
{
	if (!GEngine) return;

	// -1 means new line each time (useful for short toasts)
	GEngine->AddOnScreenDebugMessage(-1, Seconds, FColor::Yellow, Msg);
}
