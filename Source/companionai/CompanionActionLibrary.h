#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Animation/AnimSequenceBase.h"
#include "CompanionActionLibrary.generated.h"

UENUM(BlueprintType)
enum class ECompanionActionKind : uint8
{
	OneShot UMETA(DisplayName = "OneShot"),
	Loop    UMETA(DisplayName = "Loop")
};

UENUM(BlueprintType)
enum class ECompanionActionGroup : uint8
{
	Idle      UMETA(DisplayName = "Idle"),
	Listening UMETA(DisplayName = "Listening"),
	Speaking  UMETA(DisplayName = "Speaking")
};

USTRUCT(BlueprintType)
struct FCompanionActionEntry
{
	GENERATED_BODY()

	// debug label / tag
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName Tag = NAME_None;

	// When this is allowed to play
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ECompanionActionGroup Group = ECompanionActionGroup::Idle;

	// OneShot = dynamic montage in slot, Loop = optional later
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	ECompanionActionKind Kind = ECompanionActionKind::OneShot;

	// Animation to play
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UAnimSequenceBase> Anim = nullptr;

	// Weighted random selection
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.01", ClampMax = "100.0"))
	float Weight = 1.0f;

	// Prevent spamming the same action
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float CooldownSeconds = 2.0f;

	// Optional: minimum time before new action (not hard enforced, but used for tuning)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta = (ClampMin = "0.0", ClampMax = "60.0"))
	float MinPlaySeconds = 0.0f;
};

UCLASS(BlueprintType)
class COMPANIONAI_API UCompanionActionLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	// This is your “spreadsheet”
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Companion|Actions")
	TArray<FCompanionActionEntry> Actions;
};
