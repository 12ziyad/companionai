#include "ConvBodyDirectorComponent.h"
#include "RealtimeSignalsComponent.h"

#include "GameFramework/Actor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"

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

	ResetGestureSchedule();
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
	if (!Signals)
	{
		EnterIdle();
		return;
	}

	const bool bUserTalking = Signals->bUserTalking;
	const float UserEnergy = FMath::Clamp(Signals->UserEnergy, 0.f, 1.f);

	const bool bAITalking = Signals->bAITalking;
	const float AIEnergy = FMath::Clamp(Signals->AIEnergy, 0.f, 1.f);

	// ✅ speaking style selector (Talk vs LowKey)
	bSpeakLowKey = (Signals->SpeakingStyle == EDebugSpeakingStyle::LowKey);

	// ✅ intensity tier derived from AIEnergy
	IntensityTier = ComputeIntensityTier(AIEnergy);

	// 🛑 Global: user talking always wins
	if (bUserTalking)
	{
		ForceListening(UserEnergy, DeltaTime);
		UpdateSimpleNod(DeltaTime, UserEnergy);
		return;
	}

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
			SpeakAlpha = 1.f;
			ListenAlpha = 0.f;
			LookAtAlpha = 0.7f;

			HeadCadenceAmp = FMath::Lerp(0.05f, 0.25f, AIEnergy);
			HeadCadenceSpeed = FMath::Lerp(0.8f, 2.0f, AIEnergy);

			BrowAlpha = FMath::Clamp(0.15f + AIEnergy * 0.35f, 0.f, 1.f);
			MouthAlpha = FMath::Clamp(0.2f + AIEnergy * 0.8f, 0.f, 1.f);
			ShoulderMicroAlpha = 0.25f;

			const float Phase = StateTimer * HeadCadenceSpeed;
			HeadPitchDeg = FMath::Sin(Phase) * (HeadCadenceAmp * 10.f);
			HeadYawDeg = FMath::Sin(Phase * 0.85f + 1.3f) * (HeadCadenceAmp * 8.f);

			// ✅ NEW: gesture scheduler while speaking
			UpdateSpeakingGestures(DeltaTime, AIEnergy);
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

		WaitTimer = 0.f;
		NextWait = FMath::FRandRange(WaitMin, WaitMax);

		bNodActive = false;
		NodTime = 0.f;
		NodCycles = 1;

		BackchannelType = EBackchannelType::None;
	}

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

	ResetGestureSchedule();
}

void UConvBodyDirectorComponent::EnterRecover()
{
	State = EConversationBodyState::Recover;
	StateTimer = 0.f;
	BackchannelType = EBackchannelType::None;

	ResetGestureSchedule();
}

void UConvBodyDirectorComponent::EnterIdle()
{
	State = EConversationBodyState::Idle;
	StateTimer = 0.f;
	BackchannelType = EBackchannelType::None;

	ResetGestureSchedule();
}

// ============================
// ✅ NEW: Intensity + Gestures
// ============================

EIntensityTier UConvBodyDirectorComponent::ComputeIntensityTier(float AIEnergy01) const
{
	if (AIEnergy01 < TierLowMax) return EIntensityTier::Low;
	if (AIEnergy01 < TierMidMax) return EIntensityTier::Mid;
	return EIntensityTier::High;
}

void UConvBodyDirectorComponent::ResetGestureSchedule()
{
	GestureTimer = 0.f;
	NextGestureAt = FMath::FRandRange(GestureCooldownMin, GestureCooldownMax);
	LastGesturePlayed = nullptr;
}

UAnimInstance* UConvBodyDirectorComponent::GetOwnerAnimInstance() const
{
	if (!GetOwner()) return nullptr;

	USkeletalMeshComponent* Skel = GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	if (!Skel) return nullptr;

	return Skel->GetAnimInstance();
}

void UConvBodyDirectorComponent::UpdateSpeakingGestures(float DeltaTime, float AIEnergy01)
{
	if (!bAllowGesturesWhileSpeaking)
	{
		return;
	}

	// No montages assigned yet? then just do nothing (still compiles)
	if (Gestures_Low.Num() == 0 && Gestures_Mid.Num() == 0 && Gestures_High.Num() == 0)
	{
		return;
	}

	UAnimInstance* AnimInst = GetOwnerAnimInstance();
	if (!AnimInst)
	{
		return;
	}

	// If any montage already playing, don't spam
	if (AnimInst->IsAnyMontagePlaying())
	{
		return;
	}

	GestureTimer += DeltaTime;

	if (GestureTimer >= NextGestureAt)
	{
		const bool bPlayed = TryPlayGestureFromTier(ComputeIntensityTier(AIEnergy01));
		ResetGestureSchedule();

		// If none played (bucket empty), we still reset timer and try later
		(void)bPlayed;
	}
}

bool UConvBodyDirectorComponent::TryPlayGestureFromTier(EIntensityTier Tier)
{
	TArray<TObjectPtr<UAnimMontage>>* Bucket = nullptr;

	switch (Tier)
	{
	case EIntensityTier::Low:  Bucket = (TArray<TObjectPtr<UAnimMontage>>*) & Gestures_Low;  break;
	case EIntensityTier::Mid:  Bucket = (TArray<TObjectPtr<UAnimMontage>>*) & Gestures_Mid;  break;
	case EIntensityTier::High: Bucket = (TArray<TObjectPtr<UAnimMontage>>*) & Gestures_High; break;
	default: break;
	}

	if (!Bucket || Bucket->Num() == 0)
	{
		return false;
	}

	UAnimInstance* AnimInst = GetOwnerAnimInstance();
	if (!AnimInst)
	{
		return false;
	}

	// Simple random pick (avoid repeating last one if possible)
	const int32 N = Bucket->Num();
	int32 Pick = FMath::RandRange(0, N - 1);

	if (N >= 2 && (*Bucket)[Pick] == LastGesturePlayed)
	{
		Pick = (Pick + 1) % N;
	}

	UAnimMontage* Montage = (*Bucket)[Pick].Get();
	if (!Montage)
	{
		return false;
	}

	const float PlayRate = 1.0f;
	const float StartPos = 0.f;

	AnimInst->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartPos, true);
	LastGesturePlayed = Montage;

	return true;
}
