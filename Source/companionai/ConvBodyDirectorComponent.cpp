#include "ConvBodyDirectorComponent.h"
#include "RealtimeSignalsComponent.h"
#include "Math/UnrealMathUtility.h"

UConvBodyDirectorComponent::UConvBodyDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UConvBodyDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheSignals();
	EnterIdle();

	NextWait = FMath::FRandRange(WaitMin, WaitMax);
	WaitTimer = 0.f;
}

void UConvBodyDirectorComponent::CacheSignals()
{
	if (!GetOwner()) return;
	Signals = GetOwner()->FindComponentByClass<URealtimeSignalsComponent>();
}

void UConvBodyDirectorComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Signals)
	{
		CacheSignals();
	}

	UpdateStateMachine(DeltaTime);
}

void UConvBodyDirectorComponent::ToggleDebugForceListening()
{
	bDebugForceListening = !bDebugForceListening;

	// Reset nod loop when toggling ON
	if (bDebugForceListening)
	{
		WaitTimer = 0.f;
		NextWait = FMath::FRandRange(WaitMin, WaitMax);
		bNodActive = false;
		NodTime = 0.f;
		NodCycles = 1;
	}
}

void UConvBodyDirectorComponent::SetDebugForceListening(bool bEnable)
{
	bDebugForceListening = bEnable;

	if (bDebugForceListening)
	{
		WaitTimer = 0.f;
		NextWait = FMath::FRandRange(WaitMin, WaitMax);
		bNodActive = false;
		NodTime = 0.f;
		NodCycles = 1;
	}
}

void UConvBodyDirectorComponent::SetDebugListeningEnergy(float InEnergy)
{
	DebugListeningEnergy = FMath::Clamp(InEnergy, 0.f, 1.f);
}

void UConvBodyDirectorComponent::UpdateStateMachine(float DeltaTime)
{
	// If signals missing, just idle safely
	if (!Signals)
	{
		EnterIdle();
		ClearOutputsIdle();
		return;
	}

	// ✅ Decide input signals (REAL or DEBUG)
	bool  bUserTalking = Signals->bUserTalking;
	float UserEnergy = FMath::Clamp(Signals->UserEnergy, 0.f, 1.f);

	const bool  bAITalking = Signals->bAITalking;
	const float AIEnergy = FMath::Clamp(Signals->AIEnergy, 0.f, 1.f);

	// Debug override: Force Listening even if user not talking
	if (bDebugForceListening)
	{
		bUserTalking = true;
		UserEnergy = DebugListeningEnergy;
	}

	// 🛑 Global rule: user talking wins always
	if (bUserTalking)
	{
		ForceListening(UserEnergy, DeltaTime);
		UpdateSimpleNod(DeltaTime, UserEnergy);
		return;
	}

	// No user talking
	StateTimer += DeltaTime;

	switch (State)
	{
	case EConversationBodyState::Idle:
		if (bAITalking)
		{
			EnterSpeaking();
		}
		break;

	case EConversationBodyState::Listening:
		// user stopped talking -> thinking beat
		EnterThinking();
		break;

	case EConversationBodyState::Thinking:
		if (bAITalking)
		{
			EnterSpeaking();
			break;
		}
		if (StateTimer >= ThinkingTarget)
		{
			EnterIdle();
		}
		break;

	case EConversationBodyState::Speaking:
		if (!bAITalking)
		{
			EnterRecover();
		}
		else
		{
			// Speaking outputs
			SpeakAlpha = 1.f;
			ListenAlpha = 0.f;
			LookAtAlpha = 0.7f;

			HeadCadenceAmp = FMath::Lerp(0.05f, 0.25f, AIEnergy);
			HeadCadenceSpeed = FMath::Lerp(0.8f, 2.0f, AIEnergy);

			BrowAlpha = FMath::Clamp(0.15f + AIEnergy * 0.35f, 0.f, 1.f);
			MouthAlpha = FMath::Clamp(0.2f + AIEnergy * 0.8f, 0.f, 1.f);
			ShoulderMicroAlpha = 0.25f;

			// Simple speaking head motion
			const float Phase = StateTimer * HeadCadenceSpeed;
			HeadPitchDeg = FMath::Sin(Phase) * (HeadCadenceAmp * 10.f);
			HeadYawDeg = FMath::Sin(Phase * 0.85f + 1.3f) * (HeadCadenceAmp * 8.f);
		}
		break;

	case EConversationBodyState::Recover:
		if (StateTimer >= RecoverDuration)
		{
			EnterIdle();
		}
		else
		{
			const float T = 1.f - (StateTimer / RecoverDuration);

			SpeakAlpha = 0.f;
			ListenAlpha = 0.f;
			LookAtAlpha = 0.3f;

			HeadCadenceAmp = 0.05f * T;
			HeadCadenceSpeed = 0.8f;

			BrowAlpha = 0.05f * T;
			MouthAlpha = 0.f;
			ShoulderMicroAlpha = 0.1f * T;

			HeadPitchDeg = 0.f;
			HeadYawDeg = 0.f;
		}
		break;

	default:
		EnterIdle();
		break;
	}

	// Idle outputs
	if (State == EConversationBodyState::Idle)
	{
		ClearOutputsIdle();
	}
}

void UConvBodyDirectorComponent::ClearOutputsIdle()
{
	ListenAlpha = 0.f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.2f;

	HeadCadenceAmp = 0.f;
	HeadCadenceSpeed = 0.f;

	BrowAlpha = 0.f;
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = 0.f;

	HeadPitchDeg = 0.f;
	HeadYawDeg = 0.f;

	BackchannelType = EBackchannelType::None;
}

void UConvBodyDirectorComponent::ForceListening(float UserEnergy, float DeltaTime)
{
	if (State != EConversationBodyState::Listening)
	{
		State = EConversationBodyState::Listening;
		StateTimer = 0.f;

		// Reset nod loop when entering listening
		WaitTimer = 0.f;
		NextWait = FMath::FRandRange(WaitMin, WaitMax);

		bNodActive = false;
		NodTime = 0.f;
		NodCycles = 1;

		BackchannelType = EBackchannelType::None;
	}

	// Listening outputs
	ListenAlpha = 1.f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.90f;

	HeadCadenceAmp = 0.f;
	HeadCadenceSpeed = 0.f;

	BrowAlpha = FMath::Clamp(0.05f + (UserEnergy * 0.10f), 0.f, 0.25f);
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = FMath::Clamp(0.10f + (UserEnergy * 0.15f), 0.f, 0.35f);

	HeadYawDeg = 0.f;
}

float UConvBodyDirectorComponent::EvalNod01(float T01) const
{
	const float T = FMath::Clamp(T01, 0.f, 1.f);
	return FMath::Sin(T * PI);
}

void UConvBodyDirectorComponent::UpdateSimpleNod(float DeltaTime, float UserEnergy)
{
	if (!bNodActive)
	{
		WaitTimer += DeltaTime;

		const float EnergySpeed = FMath::Lerp(1.0f, 1.35f, UserEnergy);

		if (WaitTimer >= (NextWait / EnergySpeed))
		{
			WaitTimer = 0.f;
			bNodActive = true;

			NodDuration = FMath::FRandRange(NodDurMin, NodDurMax);
			NodAmpDeg = FMath::FRandRange(NodAmpMinDeg, NodAmpMaxDeg);

			NodAmpDeg *= FMath::Lerp(1.0f, 1.25f, UserEnergy);

			const float R = FMath::FRand();

			if (R < HeavyNodChance)
			{
				NodCycles = 1;
				NodDuration *= 1.35f;
				NodAmpDeg *= 1.15f;
			}
			else if (R < (HeavyNodChance + DoubleNodChance))
			{
				NodCycles = 2;
				NodAmpDeg *= 0.90f;
			}
			else
			{
				NodCycles = 1;
			}

			NodTime = 0.f;
			NextWait = FMath::FRandRange(WaitMin, WaitMax);

			BackchannelType = EBackchannelType::Nod;
			BackchannelPulse += 1;
		}

		HeadPitchDeg = 0.f;
		return;
	}

	NodTime += DeltaTime;

	const float T01 = NodTime / FMath::Max(0.001f, NodDuration);
	if (T01 >= 1.f)
	{
		bNodActive = false;
		HeadPitchDeg = 0.f;
		return;
	}

	float Curve = 0.f;

	if (NodCycles == 1)
	{
		Curve = EvalNod01(T01);
	}
	else
	{
		const float LocalT = FMath::Fmod(T01 * 2.f, 1.f);
		Curve = EvalNod01(LocalT);

		if (T01 >= 0.5f)
		{
			Curve *= 0.65f;
		}
	}

	HeadPitchDeg = Curve * NodAmpDeg;
}

void UConvBodyDirectorComponent::EnterThinking()
{
	State = EConversationBodyState::Thinking;
	StateTimer = 0.f;
	ThinkingTarget = FMath::FRandRange(ThinkingMin, ThinkingMax);

	ListenAlpha = 0.35f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.3f;

	HeadPitchDeg = 0.f;
	HeadYawDeg = 0.f;

	BrowAlpha = 0.15f;
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = 0.1f;

	BackchannelType = EBackchannelType::None;
}

void UConvBodyDirectorComponent::EnterSpeaking()
{
	State = EConversationBodyState::Speaking;
	StateTimer = 0.f;
	BackchannelType = EBackchannelType::None;
}

void UConvBodyDirectorComponent::EnterRecover()
{
	State = EConversationBodyState::Recover;
	StateTimer = 0.f;
	BackchannelType = EBackchannelType::None;
}

void UConvBodyDirectorComponent::EnterIdle()
{
	State = EConversationBodyState::Idle;
	StateTimer = 0.f;
	BackchannelType = EBackchannelType::None;
}
