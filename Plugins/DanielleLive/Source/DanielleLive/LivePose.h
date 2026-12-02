#pragma once
#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "LivePose.generated.h"

UCLASS(Transient)
class DANIELLELIVE_API ULivePose : public UAnimInstance
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Previous;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Current;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Gesture;
    float GestureTime=0, GestureWeight=0;
    float PreviousTime=0, CurrentTime=0, Blend=1;
    bool bFace=false;
    TWeakObjectPtr<USkeletalMeshComponent> SourceBody;
    TMap<FName,float> Controls;
protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

