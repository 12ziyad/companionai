#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "CompanionCharacterBase.generated.h"

// Forward declarations (avoid include spam)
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
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	// ===== Components cached from owner =====
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Companion|Refs")
	URealtimeSignalsComponent* Signals = nullptr;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Companion|Refs")
	UConvBodyDirectorComponent* BodyDirector = nullptr;

	// ===== Debug / Testing Settings =====
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug")
	bool bShowDebugHUD = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug")
	bool bAutoEnableSignalsDebugOverride = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug")
	bool bStartUserTalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug")
	bool bStartAITalking = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartUserEnergy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float StartAIEnergy = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Companion|Debug", meta = (ClampMin = "0.01", ClampMax = "1.0"))
	float DebugEnergyStep = 0.1f;

	// Internal
	bool bKeysBound = false;

	// ===== Helpers =====
	void CacheComponents();
	void EnsureSignalsDebugOverride();
	void ApplyInitialDebugValues();
	void EnsureInputBound();
	void BindDebugKeys(UInputComponent* IC);

	// ===== Input actions =====
	void ToggleUserTalking();
	void ToggleAITalking();
	void CycleSpeakingStyle();     // <<<<< THIS IS THE ONE YOUR ERRORS ARE ABOUT
	void UserEnergyUp();
	void UserEnergyDown();
	void AIEnergyUp();
	void AIEnergyDown();
	void SetModeVoice();
	void SetModeTyped();
	void ResetSignals();

	// ===== Debug HUD =====
	void DrawDebugHUD();
	void PushHUDLine(int32 Key, const FString& Msg) const;
	void PushToast(const FString& Msg, float Seconds = 2.0f) const;
};
