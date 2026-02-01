#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "CompanionActionLibrary.generated.h"

class UAnimSequenceBase;

USTRUCT(BlueprintType)
struct FCompanionActionDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Tag = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TObjectPtr<UAnimSequenceBase> Anim = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	float Weight = 1.0f;
};

UCLASS(BlueprintType)
class COMPANIONAI_API UCompanionActionLibrary : public UObject
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TArray<FCompanionActionDef> Actions;

	// ✅ picks weighted random anim by tag
	UFUNCTION(BlueprintCallable)
	const UAnimSequenceBase* PickAnimByTag(FName Tag) const;
};
