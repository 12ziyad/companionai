#pragma once
#include "Kismet/BlueprintFunctionLibrary.h"
#include "HeadRigMaintenance.generated.h"
UCLASS()
class DANIELLERIGTOOLS_API UHeadRigMaintenance : public UBlueprintFunctionLibrary
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable,Category="Danielle|Authoring")
    static int32 UnwireHeadControls(UBlueprint* Blueprint,bool Apply);
};

