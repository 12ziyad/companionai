#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "CompanionActionLibrary.generated.h"

class UAnimSequenceBase;

UENUM(BlueprintType)
enum class ECompanionActionGroup : uint8
{
	Any     UMETA(DisplayName = "Any"),
	Idle    UMETA(DisplayName = "Idle"),
	Listening UMETA(DisplayName = "Listening"),
	Speaking  UMETA(DisplayName = "Speaking")
};

UENUM(BlueprintType)
enum class ECompanionActionKind : uint8
{
	OneShot UMETA(DisplayName = "OneShot"),
	Loop    UMETA(DisplayName = "Loop")
};

USTRUCT(BlueprintType)
struct FCompanionActionDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Tag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECompanionActionGroup Group = ECompanionActionGroup::Any;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECompanionActionKind Kind = ECompanionActionKind::OneShot;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UAnimSequenceBase> Anim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Weight = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float CooldownSeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float MinPlaySeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString UseCases;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString AvoidWhen;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString EnergyLevel;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	bool bReusable = true;
};

UCLASS(BlueprintType)
class COMPANIONAI_API UCompanionActionLibrary : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FCompanionActionDef> Actions;

	// Weighted random anim pick by tag (compat)
	UFUNCTION(BlueprintCallable)
	const UAnimSequenceBase* PickAnimByTag(FName Tag) const;

	// Build the full “catalog” text sent to AI for gesture selection
	UFUNCTION(BlueprintCallable)
	FString BuildActionCatalogText(int32 MaxChars = 9000) const;

	// Helpers
	bool GetCandidatesByTag(
		FName Tag,
		TArray<const FCompanionActionDef*>& OutDefs
	) const;
};
