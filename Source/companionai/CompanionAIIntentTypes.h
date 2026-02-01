#pragma once

#include "CoreMinimal.h"
#include "CompanionAIIntentTypes.generated.h"

UENUM(BlueprintType)
enum class ECompanionIntent : uint8
{
	None    UMETA(DisplayName = "None"),
	Greet   UMETA(DisplayName = "Greet"),
	Bye     UMETA(DisplayName = "Bye"),
	Agree   UMETA(DisplayName = "Agree"),
	Disagree UMETA(DisplayName = "Disagree"),
	Confused UMETA(DisplayName = "Confused"),
	Excited UMETA(DisplayName = "Excited"),
	Sad     UMETA(DisplayName = "Sad"),
	Funny   UMETA(DisplayName = "Funny"),
	Thanks  UMETA(DisplayName = "Thanks"),
	Apology UMETA(DisplayName = "Apology"),
	Question UMETA(DisplayName = "Question")
};

UENUM(BlueprintType)
enum class ECompanionEmotion : uint8
{
	Neutral UMETA(DisplayName = "Neutral"),
	Happy   UMETA(DisplayName = "Happy"),
	Calm    UMETA(DisplayName = "Calm"),
	Shy     UMETA(DisplayName = "Shy"),
	Sad     UMETA(DisplayName = "Sad"),
	Angry   UMETA(DisplayName = "Angry"),
	Surprised UMETA(DisplayName = "Surprised"),
	Playful UMETA(DisplayName = "Playful")
};

USTRUCT(BlueprintType)
struct FAIActionCommand
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FName Tag = NAME_None;         // must match DA entry Tag

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Strength = 1.0f;         // optional multiplier
};

USTRUCT(BlueprintType)
struct FAIIntentEnvelope
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	FString DisplayText;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECompanionIntent Intent = ECompanionIntent::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	ECompanionEmotion Emotion = ECompanionEmotion::Neutral;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float Intensity = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite)
	TArray<FAIActionCommand> Actions;
};
