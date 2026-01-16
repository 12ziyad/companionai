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

	// Seeds
	DriftSeed = FMath::FRandRange(0.f, 1000.f);

	// Start cooldowns randomized so it doesn't feel clockwork
	MediumCooldown = FMath::FRandRange(MediumCooldownMin, MediumCooldownMax);
	MicroCooldown = FMath::FRandRange(MicroCooldownMin, MicroCooldownMax);
	GlanceCooldown = FMath::FRandRange(GlanceCooldownMin, GlanceCooldownMax);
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

void UConvBodyDirectorComponent::UpdateStateMachine(float DeltaTime)
{
	// If no signals, just idle safely
	if (!Signals)
	{
		EnterIdle();
		return;
	}

	const bool bUserTalking = Signals->bUserTalking;
	const float UserEnergy = FMath::Clamp(Signals->UserEnergy, 0.f, 1.f);

	const bool bAITalking = Signals->bAITalking;
	const float AIEnergy = FMath::Clamp(Signals->AIEnergy, 0.f, 1.f);

	// 🛑 GLOBAL RULE: user talking always wins
	if (bUserTalking)
	{
		ForceListening(UserEnergy, DeltaTime);
		UpdateMicroBackchannel(DeltaTime, UserEnergy);
		TryMediumBackchannel(DeltaTime, UserEnergy);
		UpdateGlanceAway(DeltaTime, UserEnergy);
		return;
	}

	// No user talking
	StateTimer += DeltaTime;

	switch (State)
	{
	case EConversationBodyState::Idle:
		if (bAITalking) EnterSpeaking();
		break;

	case EConversationBodyState::Listening:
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
			// speaking outputs (cadence driven by AIEnergy)
			SpeakAlpha = 1.f;
			ListenAlpha = 0.f;
			LookAtAlpha = 0.7f;

			HeadCadenceAmp = FMath::Lerp(0.05f, 0.25f, AIEnergy);
			HeadCadenceSpeed = FMath::Lerp(0.8f, 2.0f, AIEnergy);

			BrowAlpha = FMath::Clamp(0.15f + AIEnergy * 0.35f, 0.f, 1.f);
			MouthAlpha = FMath::Clamp(0.2f + AIEnergy * 0.8f, 0.f, 1.f);
			ShoulderMicroAlpha = 0.25f;

			// ✅ Director computes degrees for speaking too (slightly calmer)
			const float Phase = StateTimer * HeadCadenceSpeed;
			HeadPitchDeg = FMath::Sin(Phase) * HeadCadenceAmp * 55.f;
			HeadYawDeg = FMath::Sin((Phase * 0.85f) + 1.3f) * HeadCadenceAmp * 40.f;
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
}

void UConvBodyDirectorComponent::ForceListening(float UserEnergy, float DeltaTime)
{
	if (State != EConversationBodyState::Listening)
	{
		State = EConversationBodyState::Listening;
		StateTimer = 0.f;

		// reset listening specific timers
		ListeningTime = 0.f;

		MediumCooldown = FMath::FRandRange(MediumCooldownMin, MediumCooldownMax);
		MicroCooldown = FMath::FRandRange(MicroCooldownMin, MicroCooldownMax);
		MicroPulseRemaining = 0.f;

		GlanceCooldown = FMath::FRandRange(GlanceCooldownMin, GlanceCooldownMax);
		GlanceRemaining = 0.f;

		BackchannelType = EBackchannelType::None;
	}

	ListeningTime += DeltaTime;

	// Listening outputs
	ListenAlpha = 1.f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.85f;

	// ✅ Always-on listening cadence (energy driven)
	const float BaseAmp = FMath::Lerp(0.015f, 0.070f, UserEnergy);
	const float BaseSpeed = FMath::Lerp(0.40f, 1.35f, UserEnergy);

	// subtle drift so it doesn't feel mathematically constant
	const float Drift01 = 0.5f + 0.5f * FMath::Sin((ListeningTime * 0.35f) + DriftSeed);
	const float AmpDrift = FMath::Lerp(-0.008f, 0.008f, Drift01);
	const float SpeedDrift = FMath::Lerp(-0.10f, 0.10f, Drift01);

	float FinalAmp = BaseAmp + AmpDrift;
	float FinalSpeed = BaseSpeed + SpeedDrift;

	// ✅ Micro pulse adds a tiny acknowledgement kick
	if (MicroPulseRemaining > 0.f)
	{
		FinalAmp += FMath::Lerp(0.010f, 0.030f, UserEnergy);
		MicroPulseRemaining = FMath::Max(0.f, MicroPulseRemaining - DeltaTime);
	}

	HeadCadenceAmp = FMath::Clamp(FinalAmp, 0.f, 0.12f);
	HeadCadenceSpeed = FMath::Clamp(FinalSpeed, 0.f, 2.0f);

	// facial/body micro (subtle)
	BrowAlpha = FMath::Clamp(0.06f + (UserEnergy * 0.14f) + (AmpDrift * 2.0f), 0.f, 0.35f);
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = FMath::Clamp(0.10f + UserEnergy * 0.20f, 0.f, 0.40f);

	// ✅ NEW: Director generates final head degrees (Expressive Listener)
	const float Phase = ListeningTime * HeadCadenceSpeed;

	const float PitchWave = FMath::Sin(Phase);
	const float YawWave = FMath::Sin((Phase * 0.85f) + 1.3f);

	const float PitchScaleDeg = 75.f;
	const float YawScaleDeg = 55.f;

	HeadPitchDeg = PitchWave * HeadCadenceAmp * PitchScaleDeg;
	HeadYawDeg = YawWave * HeadCadenceAmp * YawScaleDeg;
}

void UConvBodyDirectorComponent::UpdateMicroBackchannel(float DeltaTime, float UserEnergy)
{
	if (State != EConversationBodyState::Listening) return;

	MicroCooldown -= DeltaTime;
	if (MicroCooldown > 0.f) return;

	// Trigger a micro pulse
	MicroPulseRemaining = FMath::FRandRange(MicroPulseDurationMin, MicroPulseDurationMax);

	// Next cooldown based on energy (higher energy -> more frequent)
	const float MinCd = FMath::Lerp(MicroCooldownMin, 0.6f, UserEnergy);
	const float MaxCd = FMath::Lerp(MicroCooldownMax, 1.6f, UserEnergy);
	MicroCooldown = FMath::FRandRange(MinCd, MaxCd);
}

void UConvBodyDirectorComponent::TryMediumBackchannel(float DeltaTime, float UserEnergy)
{
	if (State != EConversationBodyState::Listening) return;

	MediumCooldown -= DeltaTime;
	if (MediumCooldown > 0.f) return;

	// Chance influenced by energy
	const float Chance = FMath::Clamp(0.12f + (UserEnergy * 0.28f), 0.12f, 0.40f);

	if (FMath::FRand() < Chance)
	{
		BackchannelType = (FMath::FRand() < 0.70f) ? EBackchannelType::Nod : EBackchannelType::Tilt;
		BackchannelPulse += 1;
	}
	else
	{
		BackchannelType = EBackchannelType::None;
	}

	// Next medium cooldown: higher energy -> slightly more frequent
	const float MinCd = FMath::Lerp(MediumCooldownMin, 2.2f, UserEnergy);
	const float MaxCd = FMath::Lerp(MediumCooldownMax, 5.2f, UserEnergy);
	MediumCooldown = FMath::FRandRange(MinCd, MaxCd);
}

void UConvBodyDirectorComponent::UpdateGlanceAway(float DeltaTime, float UserEnergy)
{
	if (State != EConversationBodyState::Listening) return;

	// If currently glancing away, keep it short
	if (GlanceRemaining > 0.f)
	{
		GlanceRemaining = FMath::Max(0.f, GlanceRemaining - DeltaTime);

		// Lower look-at briefly (never drop to 0)
		const float Drop = FMath::Lerp(0.18f, 0.28f, UserEnergy);
		LookAtAlpha = FMath::Clamp(0.85f - Drop, 0.45f, 0.85f);

		return;
	}

	GlanceCooldown -= DeltaTime;
	if (GlanceCooldown > 0.f) return;

	// Start a glance away (rare)
	GlanceRemaining = FMath::FRandRange(GlanceDurationMin, GlanceDurationMax);

	// Reset cooldown (higher energy -> slightly more glances, but still rare)
	const float MinCd = FMath::Lerp(GlanceCooldownMin, 3.5f, UserEnergy);
	const float MaxCd = FMath::Lerp(GlanceCooldownMax, 7.5f, UserEnergy);
	GlanceCooldown = FMath::FRandRange(MinCd, MaxCd);
}

void UConvBodyDirectorComponent::EnterThinking()
{
	State = EConversationBodyState::Thinking;
	StateTimer = 0.f;
	ThinkingTarget = FMath::FRandRange(ThinkingMin, ThinkingMax);

	// Thinking outputs
	ListenAlpha = 0.35f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.3f;

	HeadCadenceAmp = 0.03f;
	HeadCadenceSpeed = 0.6f;
	BrowAlpha = 0.15f;
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = 0.1f;

	HeadPitchDeg = 0.f;
	HeadYawDeg = 0.f;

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

	HeadPitchDeg = 0.f;
	HeadYawDeg = 0.f;
}
