#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CompanionCharacterBase.generated.h"

class URealtimeSignalsComponent;
class UConvBodyDirectorComponent;

UCLASS()
class COMPANIONAI_API ACompanionCharacterBase : public ACharacter
{
	GENERATED_BODY()

public:
	ACompanionCharacterBase();

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaTime) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// --------- Core refs (auto cached) ----------
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CompanionAI|Refs")
	TObjectPtr<URealtimeSignalsComponent> Signals = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "CompanionAI|Refs")
	TObjectPtr<UConvBodyDirectorComponent> BodyDirector = nullptr;

	// --------- Debug control ----------
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug")
	bool bAutoEnableSignalsDebugOverride = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug")
	bool bShowDebugHUD = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DebugEnergyStep = 0.10f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug")
	bool bStartUserTalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartUserEnergy = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug")
	bool bStartAITalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CompanionAI|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartAIEnergy = 0.35f;

	// --------- Internals ----------
	void CacheComponents();
	void ApplyInitialDebugValues();
	void EnsureSignalsDebugOverride();

	// Input helpers
	void BindDebugKeys(UInputComponent* IC);
	void EnsureInputBound(); // fallback if not possessed

	// HUD
	void DrawDebugHUD();

	// --------- Input actions (debug) ----------
	void ToggleUserTalking();
	void ToggleAITalking();

	void UserEnergyUp();
	void UserEnergyDown();
	void AIEnergyUp();
	void AIEnergyDown();

	void SetModeVoice();
	void SetModeTyped();

	void ResetSignals();

	// Utilities
	void PushHUDLine(int32 Key, const FString& Msg) const;   // persistent (updated every tick)
	void PushToast(const FString& Msg, float Seconds = 2.0f) const; // visible for a few seconds
	static float Clamp01(float V) { return FMath::Clamp(V, 0.f, 1.f); }

private:
	// prevents double-binding keys
	bool bKeysBound = false;
};
