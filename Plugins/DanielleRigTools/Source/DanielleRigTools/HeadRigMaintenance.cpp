#include "HeadRigMaintenance.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_LookAt.h"
#include "Animation/AnimNodeBase.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphSchema.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Modules/ModuleManager.h"
IMPLEMENT_MODULE(FDefaultModuleImpl,DanielleRigTools)

int32 UHeadRigMaintenance::UnwireHeadControls(UBlueprint* Blueprint,bool Apply)
{
    if(!Blueprint)return -1;
    TArray<UEdGraph*> Graphs;Blueprint->GetAllGraphs(Graphs);
    int32 Count=0;
    for(auto* Graph:Graphs){
        TArray<UEdGraphNode*> Nodes=Graph->Nodes;
        for(UEdGraphNode* Node:Nodes){
            FName Bone;
            if(auto* Modify=Cast<UAnimGraphNode_ModifyBone>(Node))Bone=Modify->Node.BoneToModify.BoneName;
            else if(auto* Look=Cast<UAnimGraphNode_LookAt>(Node))Bone=Look->Node.BoneToModify.BoneName;
            else continue;
            const FString Name=Bone.ToString().ToLower();
            UE_LOG(LogTemp,Display,TEXT("Danielle graph %s %s %s bone=%s"),*Blueprint->GetName(),*Graph->GetName(),*Node->GetName(),*Name);
            if(!(Name=="head"||Name.StartsWith("neck_")))continue;
            UEdGraphPin* Input=nullptr;UEdGraphPin* Output=nullptr;
            for(auto* Pin:Node->Pins){
                if(Pin->PinType.PinSubCategoryObject.Get()==FComponentSpacePoseLink::StaticStruct()){
                    if(Pin->Direction==EGPD_Input)Input=Pin;else Output=Pin;
                }
            }
            if(!Input||!Output||Input->LinkedTo.Num()!=1)continue;
            ++Count;
            if(!Apply)continue;
            auto* Source=Input->LinkedTo[0];auto Destinations=Output->LinkedTo;
            Graph->Modify();Node->Modify();Blueprint->Modify();
            for(auto* Destination:Destinations){
                if(!Graph->GetSchema()->TryCreateConnection(Source,Destination))return -1;
            }
            FBlueprintEditorUtils::RemoveNode(Blueprint,Node,true);
        }
    }
    if(Apply&&Count){
        FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        if(Blueprint->Status==BS_Error)return -1;
    }
    return Count;
}

