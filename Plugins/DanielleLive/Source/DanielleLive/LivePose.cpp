#include "LivePose.h"
#include "Animation/AnimInstanceProxy.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "AnimNodes/AnimNode_CopyPoseFromMesh.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_MODULE(FDefaultModuleImpl, DanielleLive)

struct FLiveProxy final : FAnimInstanceProxy
{
    explicit FLiveProxy(UAnimInstance* Instance) : FAnimInstanceProxy(Instance) {}
    FAnimNode_CopyPoseFromMesh Copy;
    UAnimSequence* A=nullptr;
    UAnimSequence* B=nullptr;
    UAnimSequence* Gesture=nullptr;
    float GestureTime=0,GestureWeight=0;
    float TA=0, TB=0, Alpha=1;
    bool Face=false;
    TMap<FName,float> Controls;
    virtual void PreUpdate(UAnimInstance* Instance,float Dt) override
    {
        FAnimInstanceProxy::PreUpdate(Instance,Dt);
        auto* State=CastChecked<ULivePose>(Instance);
        A=State->Previous; B=State->Current; TA=State->PreviousTime; TB=State->CurrentTime;
        Alpha=State->Blend; Face=State->bFace; Controls=State->Controls;
        Gesture=State->Gesture;GestureTime=State->GestureTime;GestureWeight=State->GestureWeight;
        if (Face) {
            Copy.SourceMeshComponent=State->SourceBody;
            Copy.bUseAttachedParent=true;
            Copy.PreUpdate(Instance);
        }
    }
    virtual bool Evaluate(FPoseContext& Output) override
    {
        Output.ResetToRefPose();
        if (Face) {
            Copy.Evaluate_AnyThread(Output);
            for (const auto& Entry:Controls) Output.Curve.Set(Entry.Key,Entry.Value);
            return true;
        }
        if (!B) return true;
        FAnimationPoseData Result(Output);
        if (!A || Alpha>=1.f) B->GetAnimationPose(Result,FAnimExtractContext(double(TB)));
        else {
            FPoseContext From(Output),To(Output); From.ResetToRefPose();To.ResetToRefPose();
            FAnimationPoseData Left(From),Right(To);
            A->GetAnimationPose(Left,FAnimExtractContext(double(TA)));
            B->GetAnimationPose(Right,FAnimExtractContext(double(TB)));
            FAnimationRuntime::BlendTwoPosesTogether(Left,Right,1.f-Alpha,Result);
        }
        if(Gesture&&GestureWeight>.001f){
            FPoseContext Upper(Output);Upper.ResetToRefPose();FAnimationPoseData Data(Upper);
            Gesture->GetAnimationPose(Data,FAnimExtractContext(double(GestureTime)));
            const FBoneContainer& Bones=Output.Pose.GetBoneContainer();
            static const FName UpperBones[]={TEXT("spine_04"),TEXT("spine_05"),TEXT("clavicle_l"),TEXT("clavicle_r"),TEXT("upperarm_l"),TEXT("upperarm_r"),TEXT("lowerarm_l"),TEXT("lowerarm_r"),TEXT("hand_l"),TEXT("hand_r")};
            for(const FName Name:UpperBones){
                auto I=Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Bones.GetReferenceSkeleton().FindBoneIndex(Name)));
                if(I.IsValid())Output.Pose[I].SetRotation(FQuat::Slerp(Output.Pose[I].GetRotation(),Upper.Pose[I].GetRotation(),GestureWeight).GetNormalized());
            }
        }
        return true;
    }
};
FAnimInstanceProxy* ULivePose::CreateAnimInstanceProxy(){return new FLiveProxy(this);}
void ULivePose::DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy){delete static_cast<FLiveProxy*>(Proxy);}

