#include "ConvBodyDirectorComponent.h"
#include "RealtimeSignalsComponent.h"

UConvBodyDirectorComponent::UConvBodyDirectorComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UConvBodyDirectorComponent::BeginPlay()
{
	Super::BeginPlay();
	CacheSignals();
	EnterIdle();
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
	const float UserEnergy = Signals->UserEnergy;

	const bool bAITalking = Signals->bAITalking;
	const float AIEnergy = Signals->AIEnergy;

	// 🛑 GLOBAL RULE: user talking always wins
	if (bUserTalking)
	{
		ForceListening();
		TryBackchannel(DeltaTime, bUserTalking, UserEnergy);
		return;
	}

	// No user talking
	StateTimer += DeltaTime;

	switch (State)
	{
	case EConversationBodyState::Idle:
		// If AI starts talking, go to speaking
		if (bAITalking) EnterSpeaking();
		break;

	case EConversationBodyState::Listening:
		// user stopped talking → thinking beat
		EnterThinking();
		break;

	case EConversationBodyState::Thinking:
		// if AI starts talking during thinking, go speak
		if (bAITalking)
		{
			EnterSpeaking();
			break;
		}
		// else wait a bit then go idle (still no AI)
		if (StateTimer >= ThinkingTarget)
		{
			EnterIdle();
		}
		break;

	case EConversationBodyState::Speaking:
		// AI stops → recover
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

			HeadCadenceAmp = FMath::Lerp(0.05f, 0.25f, FMath::Clamp(AIEnergy, 0.f, 1.f));
			HeadCadenceSpeed = FMath::Lerp(0.8f, 2.0f, FMath::Clamp(AIEnergy, 0.f, 1.f));

			BrowAlpha = FMath::Clamp(0.15f + AIEnergy * 0.35f, 0.f, 1.f);
			MouthAlpha = FMath::Clamp(0.2f + AIEnergy * 0.8f, 0.f, 1.f);
			ShoulderMicroAlpha = 0.25f;
		}
		break;

	case EConversationBodyState::Recover:
		// settle down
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
	}
}

void UConvBodyDirectorComponent::ForceListening()
{
	if (State != EConversationBodyState::Listening)
	{
		State = EConversationBodyState::Listening;
		StateTimer = 0.f;
	}

	// Listening outputs
	ListenAlpha = 1.f;
	SpeakAlpha = 0.f;
	LookAtAlpha = 0.85f;

	HeadCadenceAmp = 0.f;
	HeadCadenceSpeed = 0.f;
	BrowAlpha = 0.1f;
	MouthAlpha = 0.f;
	ShoulderMicroAlpha = 0.15f;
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
}

void UConvBodyDirectorComponent::EnterSpeaking()
{
	State = EConversationBodyState::Speaking;
	StateTimer = 0.f;

	// reset backchannel on speaking
	BackchannelType = EBackchannelType::None;
}

void UConvBodyDirectorComponent::EnterRecover()
{
	State = EConversationBodyState::Recover;
	StateTimer = 0.f;
}

void UConvBodyDirectorComponent::EnterIdle()
{
	State = EConversationBodyState::Idle;
	StateTimer = 0.f;
}

void UConvBodyDirectorComponent::TryBackchannel(float DeltaTime, bool bUserTalking, float UserEnergy)
{
	if (!bUserTalking) return;

	BackchannelCooldown -= DeltaTime;
	if (BackchannelCooldown > 0.f) return;

	// Simple probability: more energy = slightly more chance
	const float Chance = FMath::Clamp(0.10f + (UserEnergy * 0.25f), 0.10f, 0.35f);

	if (FMath::FRand() < Chance)
	{
		BackchannelType = (FMath::FRand() < 0.7f) ? EBackchannelType::Nod : EBackchannelType::Tilt;
		BackchannelPulse += 1;
	}
	else
	{
		BackchannelType = EBackchannelType::None;
	}

	BackchannelCooldown = FMath::FRandRange(BackchannelCooldownMin, BackchannelCooldownMax);
}
