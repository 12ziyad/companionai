#include "RoomDirector.h"
#include "Engine/Canvas.h"
#include "LivePose.h"
#include "Animation/AnimSequence.h"
#include "AnimationRuntime.h"
#include "Engine/SkeletalMesh.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Interfaces/IPv4/IPv4Address.h"
#include "Common/UdpSocketBuilder.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "SpeechPlayback.h"
#include "Misc/Base64.h"

ARoomDirector::ARoomDirector(){PrimaryActorTick.bCanEverTick=true; PrimaryActorTick.TickGroup=TG_PrePhysics;}
void ARoomDirector::Message(const FString& Text){
    UE_LOG(LogTemp,Display,TEXT("Danielle: %s"),*Text);
    if(GEngine&&!Demo)GEngine->AddOnScreenDebugMessage(670,6,FColor(211,238,226),Text);
}
void ARoomDirector::BeginPlay(){
    Super::BeginPlay();
    Demo=FParse::Param(FCommandLine::Get(),TEXT("DaniellePreview"));
    DialogueProof=FParse::Param(FCommandLine::Get(),TEXT("DanielleDialogueProof"));
    FullBodyProof=FParse::Param(FCommandLine::Get(),TEXT("DanielleFullBodyProof"));
    SilentShowcase=FParse::Param(FCommandLine::Get(),TEXT("DanielleSilentShowcase"));
    Viewer=UGameplayStatics::GetPlayerController(this,0);
    if(!Danielle||!Camera||!Viewer.IsValid())return;
    Home=Danielle->GetActorLocation();
    TInlineComponentArray<USkeletalMeshComponent*> Pieces(Danielle);
    USkeletalMeshComponent* BodyMesh=nullptr;
    USkeletalMeshComponent* FaceMesh=nullptr;
    for(auto* Piece:Pieces){
        if(Piece->GetFName()==TEXT("Body"))BodyMesh=Piece;
        if(Piece->GetFName()==TEXT("Face"))FaceMesh=Piece;
    }
    if(!BodyMesh||!FaceMesh){Message(TEXT("Danielle's body or face is missing"));return;}
    if(const USkeletalMesh* Mesh=BodyMesh->GetSkeletalMeshAsset()){
        const auto& Ref=Mesh->GetRefSkeleton();
        const int32 Head=Ref.FindBoneIndex(TEXT("head"));
        const int32 Left=Ref.FindBoneIndex(TEXT("upperarm_l")), Right=Ref.FindBoneIndex(TEXT("upperarm_r"));
        if(Head!=INDEX_NONE)RestHeadRotation=FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref,Head).GetRotation();
        if(Left!=INDEX_NONE&&Right!=INDEX_NONE)
            LeftEyeSign=FMath::Sign(FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref,Left).GetLocation().X-FAnimationRuntime::GetComponentSpaceTransformRefPose(Ref,Right).GetLocation().X);
    }
    BodyMesh->AddTickPrerequisiteActor(this);
    BodyMesh->SetAnimInstanceClass(ULivePose::StaticClass());
    Body=Cast<ULivePose>(BodyMesh->GetAnimInstance());
    FaceMesh->AddTickPrerequisiteComponent(BodyMesh);
    FaceMesh->SetAnimInstanceClass(ULivePose::StaticClass());
    Face=Cast<ULivePose>(FaceMesh->GetAnimInstance());
    if(Face){Face->bFace=true;Face->SourceBody=BodyMesh;}
    Viewer->SetViewTarget(Camera);
    Viewer->bAutoManageActiveCameraTarget=false;
    if(APawn* PlayerPawn=Viewer->GetPawn())PlayerPawn->SetActorHiddenInGame(true);
    if(auto* CVar=IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))CVar->Set(2,ECVF_SetByCode);
    Play(TEXT("greet"));
    Hold=DialogueProof?11.f:(Demo?2.8f:4.f);
    if(SilentShowcase)Hold=120;
    Socket=FUdpSocketBuilder(TEXT("Danielle voice")).AsNonBlocking().WithReceiveBufferSize(1024*1024).BoundToAddress(FIPv4Address::InternalLoopback).BoundToPort(39148);
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("DanielleVoiceCheck"))){
        SpeechPlayback=MakeShared<FDanielleSpeechPlayback>();
        if(!SpeechPlayback->Initialize())SpeechPlayback.Reset();
        UE_LOG(LogTemp,Display,TEXT("Speech check ready=%d"),Socket&&SpeechPlayback.IsValid());
    }
#endif
    Message(TEXT("1 walk   2 sit   3 stand   4 listen   5 explain   G gestures   |   V voice"));
    Frame(5.f);
}
void ARoomDirector::Play(FName Key,float Rate,float Offset){
    auto* Found=Motions.Find(Key);
    if(!Body||!Found||!Found->Get())return;
    Body->Previous=Body->Current;Body->PreviousTime=Body->CurrentTime;
    PreviousSpeed=Speed;Speed=Rate;Body->Current=Found->Get();
    Body->CurrentTime=Offset;StartTime=Offset;Body->Blend=Body->Previous?0.f:1.f;
    Motion=Key;Age=0;
    UE_LOG(LogTemp,Display,TEXT("Danielle motion %s"),*Key.ToString());
}
void ARoomDirector::Walk(bool bChair){
    if(State==EPosture::Seated){Stand();return;}
    if(State==EPosture::SittingDown||State==EPosture::Rising)return;
    ToChair=bChair;
    TurningToListen=false;
    if(ToChair)Goal=ChairApproach;
    else{
        const FVector Corners[]={Home+FVector(60,92,0),Home+FVector(-36,133,0),Home+FVector(75,-7,0),Home};
        ++Visits;int32 i=FMath::RandRange(0,3);Goal=Corners[i];
        if(FVector::DistSquared2D(Danielle->GetActorLocation(),Goal)<1800)Goal=Corners[(i+1)%4];
    }
    StartTurn((Goal-Danielle->GetActorLocation()).Rotation().Yaw-90.f,false);
}
void ARoomDirector::StartTurn(float DesiredYaw,bool AtChair){
    PivotStartYaw=Danielle->GetActorRotation().Yaw;
    const float Diff=FMath::FindDeltaAngleDegrees(PivotStartYaw,DesiredYaw);
    PivotAtChair=AtChair;
    if(FMath::Abs(Diff)<(AtChair?9.f:27.f)){
        if(TurningToListen){
            TurningToListen=false;State=EPosture::Standing;Hold=FMath::FRandRange(5.f,9.f);Play(Speaking>0?TEXT("talk"):TEXT("listen"));return;
        }
        State=AtChair?EPosture::SittingDown:EPosture::Walking;
        if(AtChair){Play(TEXT("sit"),1.05f);}else{Play(TEXT("walk"),WalkDistanceSamples.Num() >= 2 ? .40f : .48f);}
        return;
    }
    PivotAmount=FMath::Clamp(Diff,-90.f,90.f);
    State=EPosture::Pivoting;
    Play(PivotAmount<0?TEXT("pivotL"):TEXT("pivotR"),1.f);
}
void ARoomDirector::Stand(){
    if(State!=EPosture::Seated)return;
    State=EPosture::Rising;Play(TEXT("rise"),1.12f);
}
void ARoomDirector::Listen(){
    const bool NewTurn=Attentive<=0 || Speaking>0;
    Attentive=2.2f;
    Speaking=0;
    if(!NewTurn)return;
    if(State==EPosture::Seated&&Hold<=0){Stand();return;}
    if(State==EPosture::Standing&&Camera){
        const float Y=(Camera->GetActorLocation()-Danielle->GetActorLocation()).Rotation().Yaw-90.f;
        if(FMath::Abs(FMath::FindDeltaAngleDegrees(Danielle->GetActorRotation().Yaw,Y))>35.f){TurningToListen=true;StartTurn(Y,false);return;}
    }
    if(State==EPosture::Standing){
        if(Time<SeriousUntil&&Motion==TEXT("serious"))return;
        const int32 Take=ListeningTurns++%3;
        if(Take==2&&Motions.Contains(TEXT("shiftRight")))Play(TEXT("shiftRight"),.78f,1.25f);
        else Play(TEXT("listen"),.86f,Take==1?7.4f:.2f);
    }
}
void ARoomDirector::Respond(){
    const bool NewTurn=Speaking<=0 || Attentive>0;
    Speaking=2.5f;
    Attentive=0;
    if(!NewTurn)return;
    if(State==EPosture::Seated&&Hold<=0){Stand();return;}
    if(State!=EPosture::Standing)return;
    if(Time<SeriousUntil&&Motions.Contains(TEXT("serious"))){
        if(Motion!=TEXT("serious"))Play(TEXT("serious"),.85f,1.1f);
    }else if(Hold<=0&&!Demo&&Time>NextAmbient){
        Walk(false);NextAmbient=Time+17.f;
    }else Play(FMath::RandBool()?TEXT("explain"):TEXT("talk"),.93f);
}
void ARoomDirector::ToggleVoice(){
    CaptionCues.Reset();
    LastCaptionFrame = INDEX_NONE;
    if(VoiceProc.IsValid()&&FPlatformProcess::IsProcRunning(VoiceProc)){
        FPlatformProcess::TerminateProc(VoiceProc,true);FPlatformProcess::CloseProc(VoiceProc);
#if WITH_EDITOR
        if(SpeechPlayback)SpeechPlayback->Stop();
#endif
        Message(TEXT("Microphone off"));return;
    }
    if(VoiceProc.IsValid())FPlatformProcess::CloseProc(VoiceProc);
    const FString Interpreter=FPaths::Combine(FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA")),TEXT("CompanionVoice/runtime/Scripts/python.exe"));
    const FString Script=FPaths::ConvertRelativePathToFull(FPaths::ProjectDir()/TEXT("Voice/companion_voice.py"));
    if(!Socket||!FPaths::FileExists(Interpreter)||!FPaths::FileExists(Script)){Message(TEXT("Voice runtime unavailable"));return;}
    FString Arguments=FString::Printf(TEXT("\"%s\""),*Script);
#if WITH_EDITOR
    if(!SpeechPlayback){
        SpeechPlayback=MakeShared<FDanielleSpeechPlayback>();
        if(!SpeechPlayback->Initialize()){SpeechPlayback.Reset();Message(TEXT("MetaHuman speech model unavailable"));return;}
    }
    SpeechPlayback->Stop();
    Arguments+=TEXT(" --unreal-playback");
#endif
    Serial=0;
    VoiceProc=FPlatformProcess::CreateProc(*Interpreter,*Arguments,false,true,true,nullptr,0,nullptr,nullptr);
    Message(TEXT("Opening Tiffany voice session..."));
}
void ARoomDirector::ReceiveVoice(){
    if(!Socket)return;
    uint32 N=0;
    for(int n=0;n<40&&Socket->HasPendingData(N);++n){
        uint8 Buf[4097];int32 Read=0;
        if(!Socket->Recv(Buf,4096,Read)||Read<=0)break;
        Buf[Read]=0;TSharedPtr<FJsonObject> J;
        auto Reader=TJsonReaderFactory<>::Create(FString(UTF8_TO_TCHAR(reinterpret_cast<char*>(Buf))));
        if(!FJsonSerializer::Deserialize(Reader,J)||!J)continue;
        FString NewCaption;
        int32 CueFrame;
        if (J->TryGetStringField(TEXT("caption"), NewCaption) && J->TryGetNumberField(TEXT("captionFrame"), CueFrame)) {
            CaptionCues.Add(CueFrame, NewCaption.Left(900));
            continue;
        }
        if (J->HasField(TEXT("voiceReset")) || J->HasField(TEXT("error"))) {
            CaptionCues.Reset();
            LastCaptionFrame = INDEX_NONE;
        }
        FString Err;
        if(J->TryGetStringField(TEXT("error"),Err)){
#if WITH_EDITOR
            if(SpeechPlayback)SpeechPlayback->Stop();
#endif
            Message(TEXT("Tiffany unavailable: ")+Err);continue;
        }
#if WITH_EDITOR
        FString PCM;
        if(SpeechPlayback && J->TryGetStringField(TEXT("pcm"),PCM)){
            TArray<uint8> Bytes; int32 Index=0;
            if(J->TryGetNumberField(TEXT("index"),Index)&&FBase64::Decode(PCM,Bytes)
                &&!SpeechPlayback->Push(this,Bytes,Index)){
                SpeechPlayback->Stop();Message(TEXT("Voice frame could not be played"));
            }
            continue;
        }
        if(SpeechPlayback&&J->HasField(TEXT("voiceReset"))){SpeechPlayback->Stop();continue;}
        if(SpeechPlayback&&J->HasField(TEXT("voiceTail"))){SpeechPlayback->Finish();continue;}
#endif
        bool L=false,T=false;
        J->TryGetBoolField(TEXT("listening"),L);J->TryGetBoolField(TEXT("talking"),T);
        if(L)Listen();else if(T)Respond();
        if(L)Speaking=0;
        VoiceEverConnected=true;LastVoice=Time;
        double V=0;
        if(J->TryGetNumberField(TEXT("jaw"),V))Jaw=FMath::Clamp(float(V),0.f,1.f);
        if(J->TryGetNumberField(TEXT("round"),V))Round=FMath::Clamp(float(V),0.f,1.f);
        if(J->TryGetNumberField(TEXT("wide"),V))Wide=FMath::Clamp(float(V),0.f,1.f);
        if(J->TryGetNumberField(TEXT("sibilant"),V))Hiss=FMath::Clamp(float(V),0.f,1.f);
        if(J->TryGetNumberField(TEXT("serial"),V)&&int(V)>Serial){
            Serial=int(V);FString A;J->TryGetStringField(TEXT("action"),A);
            if(A=="sit")Walk(true);else if(A=="stand")Stand();else if(A=="walk")Walk(false);
            else {
                FName Gesture=TEXT("nod");
                if(A=="amused"){Emotion=TEXT("Joy-02_Amusement");Gesture=TEXT("amused");}
                else if(A=="concern"||A=="serious"){
                    Emotion=A=="concern"?TEXT("Fear-01_Concern"):TEXT("Surprise-01_Alertness");
                    SeriousUntil=Time+12.f;
                    if(Motions.Contains(TEXT("serious")))Gesture=TEXT("serious");
                }
                else if(A=="thinking"){Emotion=TEXT("Surprise-01_Alertness");Gesture=TEXT("thinking");}
                else if(A=="surprise"){Emotion=TEXT("Surprise-02_Wonder");Gesture=TEXT("curious");}
                EmotionUntil=Time+2.5f;
                if(A=="concern"&&State==EPosture::Seated&&Time>NextClose){FramingCloseUntil=Time+3.f;NextClose=Time+90.f;}
                if(Gesture==TEXT("serious")&&Motion!=Gesture)this->Gesture(Gesture);
                else if(State==EPosture::Standing&&Age>.5f&&Motion!=Gesture)Play(Gesture,.95f);
            }
        }
    }
}
float ARoomDirector::WalkDistanceAt(float AnimationTime, float ClipLength) const
{
    const float Cycles = AnimationTime / ClipLength;
    const int32 Completed = FMath::FloorToInt(Cycles);
    const int32 Last = WalkDistanceSamples.Num() - 1;
    const float Sample = (Cycles - Completed) * Last;
    const int32 Index = FMath::Min(FMath::FloorToInt(Sample), Last - 1);
    const float WithinCycle = FMath::Lerp(WalkDistanceSamples[Index], WalkDistanceSamples[Index + 1], Sample - Index);
    return Completed * WalkDistanceSamples.Last() + WithinCycle;
}

void ARoomDirector::Perform(float Dt){
    Age+=Dt; Hold-=Dt;
    if(!Body->Current)return;
    auto advance=[](float T,float Length,bool Loop){return Loop?FMath::Fmod(T,FMath::Max(Length,.01f)):FMath::Min(T,Length);};
    const bool Loop=Motion==TEXT("walk")||Motion==TEXT("seat")||Motion==TEXT("listen")||Motion==TEXT("idle");
    Body->CurrentTime=advance(StartTime+Age*Speed,Body->Current->GetPlayLength(),Loop);
    if(Body->Previous&&Body->Blend<1.f){
        Body->PreviousTime=FMath::Min(Body->PreviousTime+Dt*PreviousSpeed,Body->Previous->GetPlayLength());
        float A=FMath::Clamp(Age/BlendDuration,0.f,1.f);Body->Blend=A*A*(3-2*A);
    }
    FVector P=Danielle->GetActorLocation();
    auto faceYaw=[&](float Y,float rate){FRotator R=Danielle->GetActorRotation();R.Yaw=FMath::FixedTurn(R.Yaw,Y,rate*Dt);Danielle->SetActorRotation(R);};
    if(State==EPosture::Pivoting){
        float F=FMath::Clamp((Body->CurrentTime/Body->Current->GetPlayLength()-.06f)/.88f,0.f,1.f);F=F*F*(3.f-2.f*F);
        Danielle->SetActorRotation(FRotator(0,PivotStartYaw+PivotAmount*F,0));
        if(Body->CurrentTime>=Body->Current->GetPlayLength()-.04f)
            StartTurn(PivotAtChair?0.f:((TurningToListen?Camera->GetActorLocation():Goal)-P).Rotation().Yaw-90.f,PivotAtChair);
    }else if(State==EPosture::Walking){
        FVector Diff=Goal-P;Diff.Z=0;const float D=Diff.Size();
        if(D>3.f){
            float Y=Diff.Rotation().Yaw-90.f;
            faceYaw(Y,75.f);
            float Facing=FMath::Max(0.f,FMath::Cos(FMath::DegreesToRadians(FMath::FindDeltaAngleDegrees(Danielle->GetActorRotation().Yaw,Y))));
            float Travel = 102.f * Dt;
            const float Length = Body->Current->GetPlayLength();
            if (WalkDistanceSamples.Num() >= 2 && Length > UE_SMALL_NUMBER)
            {
                const float Now = StartTime + Age * Speed;
                const float Before = StartTime + FMath::Max(0.f, Age - Dt) * Speed;
                Travel = WalkDistanceAt(Now, Length) - WalkDistanceAt(Before, Length);
            }
            Danielle->SetActorLocation(P+Diff.GetSafeNormal()*FMath::Min(D,Travel*Facing));
        }else if(ToChair){++Visits;StartTurn(0,true);}
        else{TurningToListen=true;StartTurn((Camera->GetActorLocation()-P).Rotation().Yaw-90.f,false);}
    }else if(State==EPosture::SittingDown&&Body->CurrentTime>=Body->Current->GetPlayLength()-.03){
        State=EPosture::Seated;Play(TEXT("seat"));Hold=SilentShowcase?120.f:(Demo?4.f:FMath::FRandRange(13.f,23.f));
    }else if(State==EPosture::Rising&&Body->CurrentTime>=Body->Current->GetPlayLength()-.03){
        State=EPosture::Standing;
        Play(Time<SeriousUntil&&Motions.Contains(TEXT("serious"))?TEXT("serious"):(Speaking>0?TEXT("talk"):(Attentive>0?TEXT("listen"):TEXT("idle"))));
        Hold=3;ToChair=false;
    }else if(State==EPosture::Seated&&Hold<0&&Attentive<=0&&Speaking<=0){Stand();}
    else if(State==EPosture::Standing){
        if(!SilentShowcase&&Hold<0&&Attentive<=0&&Speaking<=0){Walk((Demo&&Visits==0)||(Visits%3==1&&FVector::DistSquared2D(P,ChairApproach)>8100));}
        else if(!Loop&&Body->CurrentTime>=Body->Current->GetPlayLength()-.04){Play(TEXT("idle"));}
    }
}
void ARoomDirector::Frame(float Dt){
    const FVector P=Danielle->GetActorLocation();
    const bool Seated=State==EPosture::Seated;
    const bool Close=Seated&&Time<FramingCloseUntil;
    USkeletalMeshComponent* M=Body?Body->GetSkelMeshComponent():nullptr;
    FVector Middle=P+FVector(0,0,86);
    if(M&&Time>.1f){
        const FVector Head=M->GetSocketLocation(TEXT("head"));
        const FVector Foot=(M->GetSocketLocation(TEXT("ball_l"))+M->GetSocketLocation(TEXT("ball_r")))*.5;
        Middle=(Head+Foot)*.5;
        Middle.Z=FMath::Max(P.Z+65.,(Head.Z+13.+Foot.Z-5.)*.5);
    }
    if(Close)Middle.Z+=12;
    const float S=CameraReady?1.f-FMath::Exp(-3.4f*Dt):1.f;
    CameraFocus=FMath::Lerp(CameraReady?CameraFocus:Middle,Middle,S);
    const FVector Axis=FVector(.37,.919,.14).GetSafeNormal();
    const FVector Desired=CameraFocus+Axis*(Close?265.f:349.f);
    Camera->SetActorLocation(CameraReady?FMath::Lerp(Camera->GetActorLocation(),Desired,1.f-FMath::Exp(-2.8f*Dt)):Desired);
    Camera->SetActorRotation((CameraFocus-Camera->GetActorLocation()).Rotation());
    Camera->GetCameraComponent()->SetFieldOfView(60.f);
    CameraReady=true;
    if(FullBodyProof&&M&&Time>1.f){
        auto ScreenY=[&](const FVector& Location){
            const FVector Local=Camera->GetActorTransform().InverseTransformPosition(Location);
            return float(.5-.5*Local.Z*Camera->GetCameraComponent()->AspectRatio/(FMath::Max(1.,Local.X)*FMath::Tan(FMath::DegreesToRadians(30.))));
        };
        MinHeadroom=FMath::Min(MinHeadroom,ScreenY(M->GetSocketLocation(TEXT("head"))+FVector(0,0,15)));
        for(FName N:{FName(TEXT("ball_l")),FName(TEXT("ball_r")),FName(TEXT("foot_l")),FName(TEXT("foot_r"))})
            MinFootroom=FMath::Min(MinFootroom,1.f-ScreenY(M->GetSocketLocation(N)-FVector(0,0,6)));
        FQuat Current=M->GetSocketQuaternion(TEXT("spine_05")).Inverse()*M->GetSocketQuaternion(TEXT("head"));
        if(MeasuredFrames>0&&Dt>.001f)MaxHeadRate=FMath::Max(MaxHeadRate,float(FMath::RadiansToDegrees(Current.AngularDistance(LastHead))/Dt));
        LastHead=Current;
        if(++MeasuredFrames%120==0)UE_LOG(LogTemp,Display,TEXT("Danielle framing samples=%d minHead=%.3f minFeet=%.3f maxHeadDegPerSecond=%.1f"),MeasuredFrames,MinHeadroom,MinFootroom,MaxHeadRate);
    }
}
void ARoomDirector::Tick(float Dt){
    Super::Tick(Dt);if(!Body||!Face||!Viewer.IsValid())return;
    Time+=Dt;Attentive=FMath::Max(0.f,Attentive-Dt);Speaking=FMath::Max(0.f,Speaking-Dt);
    auto* P=Viewer.Get();
    if(!SilentShowcase&&P->WasInputKeyJustPressed(EKeys::V))ToggleVoice();
    if(P->WasInputKeyJustPressed(EKeys::One))Walk(false);
    if(P->WasInputKeyJustPressed(EKeys::Two))Walk(true);
    if(P->WasInputKeyJustPressed(EKeys::Three))Stand();
    if(P->WasInputKeyJustPressed(EKeys::Four))Listen();
    if(P->WasInputKeyJustPressed(EKeys::Five))Respond();
    if(!SilentShowcase&&(P->WasInputKeyJustPressed(EKeys::Six)||(DialogueProof&&RehearsalStart<0&&Time>2.3f)))Rehearse();
    if(SilentShowcase)Showcase();
    else if(P->WasInputKeyJustPressed(EKeys::G)||(!Demo&&State==EPosture::Standing&&Time>NextAmbient&&Attentive<=0&&Speaking<=0&&(Motion==TEXT("listen")||Motion==TEXT("idle")))){
        static const FName Options[]={TEXT("sleeve"),TEXT("approve"),TEXT("open"),TEXT("hair"),TEXT("stretch"),TEXT("relief"),TEXT("brush"),TEXT("bye")};
        Gesture(Options[Variation++%UE_ARRAY_COUNT(Options)]);NextAmbient=Time+FMath::FRandRange(12.f,17.f);
    }
    if(FullBodyProof&&!SilentShowcase){
        if(ProofBeat==0&&State==EPosture::Seated){Rehearse();Hold=10.f;++ProofBeat;}
        if(ProofBeat==1&&Time>37&&State==EPosture::Walking){Respond();++ProofBeat;}
        if(ProofBeat==2&&Time>47&&State==EPosture::Standing){Rehearse();Hold=9.f;++ProofBeat;}
    }
    ReceiveVoice();Perform(Dt);Frame(Dt);
    if(Time>LastVoice+.14){Jaw=Round=Wide=Hiss=0.f;}
    if(Time>BlinkAt){BlinkAt=Time+FMath::FRandRange(2.7,6.1);BlinkAge=0;}else BlinkAge+=Dt;
    const float Blink=BlinkAge<.18f?FMath::Sin(PI*BlinkAge/.18f):0.f;
    Smile=FMath::FInterpTo(Smile,Motion==TEXT("hello")?.42f:(Speaking>0?.2f:.065f),Dt,2.4f);
    Face->Controls.Reset();
    auto Set=[&](FName N,float V){Face->Controls.FindOrAdd(N)=V;};
    if(auto* M=Body->GetSkelMeshComponent();Camera&&M&&M->DoesSocketExist(TEXT("head"))){
        const FTransform Head=M->GetSocketTransform(TEXT("head"));
        const FVector Target=Camera->GetActorLocation()-(Head.GetLocation()+FVector(0,0,7));
        const FVector Aim=RestHeadRotation.RotateVector(Head.GetRotation().UnrotateVector(Target));
        const FVector2D Angles(FMath::RadiansToDegrees(FMath::Atan2(Aim.X,Aim.Y))*LeftEyeSign/36.,
            FMath::RadiansToDegrees(FMath::Atan2(Aim.Z,Aim.Size2D()))/32.);
        // Ease eye contact when the walking direction puts the viewer behind the shoulder.
        const float Visible=FMath::Clamp(float(Aim.Y/FMath::Max(1.,Aim.Size()))*2.f,0.f,1.f);
        EyeAim=FMath::Vector2DInterpTo(EyeAim,Angles.ClampAxes(-.86,.86)*Visible,Dt,12.f);
        Set(TEXT("CTRL_expressions_eyeLookLeftL"),FMath::Max(0.,EyeAim.X));Set(TEXT("CTRL_expressions_eyeLookLeftR"),FMath::Max(0.,EyeAim.X));
        Set(TEXT("CTRL_expressions_eyeLookRightL"),FMath::Max(0.,-EyeAim.X));Set(TEXT("CTRL_expressions_eyeLookRightR"),FMath::Max(0.,-EyeAim.X));
        Set(TEXT("CTRL_expressions_eyeLookUpL"),FMath::Max(0.,EyeAim.Y));Set(TEXT("CTRL_expressions_eyeLookUpR"),FMath::Max(0.,EyeAim.Y));
        Set(TEXT("CTRL_expressions_eyeLookDownL"),FMath::Max(0.,-EyeAim.Y));Set(TEXT("CTRL_expressions_eyeLookDownR"),FMath::Max(0.,-EyeAim.Y));
    }
    Set(TEXT("CTRL_expressions_eyeBlinkL"),Blink);Set(TEXT("CTRL_expressions_eyeBlinkR"),Blink*.97f);
    Set(TEXT("CTRL_expressions_mouthCornerPullL"),Smile);Set(TEXT("CTRL_expressions_mouthCornerPullR"),Smile*.88f);
    Set(TEXT("CTRL_expressions_browRaiseInnerL"),Attentive>0?.14f:.045f);Set(TEXT("CTRL_expressions_browRaiseInnerR"),Attentive>0?.11f:.03f);
    Set(TEXT("CTRL_expressions_jawOpen"),Jaw*.7f);
    for(const auto* N:{TEXT("CTRL_expressions_mouthLipsPurseUL"),TEXT("CTRL_expressions_mouthLipsPurseUR"),TEXT("CTRL_expressions_mouthLipsPurseDL"),TEXT("CTRL_expressions_mouthLipsPurseDR")})Set(N,Round*.38f);
    Set(TEXT("CTRL_expressions_mouthStretchL"),Wide*.32f);Set(TEXT("CTRL_expressions_mouthStretchR"),Wide*.32f);
    Set(TEXT("CTRL_expressions_tongueUp"),Hiss*.35f);
    ApplyExpression(Dt);
#if WITH_EDITOR
    float SpeechLevel=0;
    const bool Presenting = SpeechPlayback && SpeechPlayback->Present(Face->Controls,SpeechLevel);
    if (Presenting && SpeechLevel>.008f) Respond();
    UpdateCaption(Presenting ? SpeechPlayback->PlaybackFrame() : INDEX_NONE, Dt);
#else
    UpdateCaption(Speaking > 0 && Time < LastVoice + .2f ? 0 : INDEX_NONE, Dt);
#endif
}
void ARoomDirector::UpdateCaption(int32 Frame, float Dt)
{
    auto* Hud = Viewer.IsValid() ? Cast<ADanielleCaptionHUD>(Viewer->GetHUD()) : nullptr;
    if (!Hud) return;
    int32 Cue = INDEX_NONE;
    for (const auto& Pair : CaptionCues)
        if (Pair.Key <= Frame && Pair.Key > Cue) Cue = Pair.Key;
    FString Text;
    if (Cue != INDEX_NONE) {
        Text = CaptionCues[Cue];
        for (auto It = CaptionCues.CreateIterator(); It; ++It)
            if (It.Key() < Cue) It.RemoveCurrent();
    } else if (Frame == INDEX_NONE && LastCaptionFrame != INDEX_NONE) {
        CaptionCues.Remove(LastCaptionFrame);
    }
    PopupAge = Text.IsEmpty() ? 0.f : PopupAge + Dt;
    LastCaptionFrame = Cue;
    Hud->Caption = MoveTemp(Text);
    Hud->PopupAge = PopupAge;
    if (!Hud->Caption.IsEmpty())
        Hud->Anchor = Body->GetSkelMeshComponent()->GetSocketLocation(TEXT("head"));
}

void ADanielleCaptionHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas || Caption.IsEmpty() || !PlayerOwner) return;
    FVector2D Head;
    if (!PlayerOwner->ProjectWorldLocationToScreen(Anchor, Head, true)) return;
    UFont* Font = GEngine->GetMediumFont();
    const float Unit = FMath::Clamp(Canvas->ClipY / 720.f, .65f, 2.f);
    const float Progress = FMath::Clamp(PopupAge / .17f, 0.f, 1.f) - 1.f;
    const float Pop = 1.f + .11f * Progress*Progress * (2.5f*Progress+1.5f);
    const float Scale = 1.22f * Unit * Pop;
    const float MaxWidth = FMath::Min(355.f*Unit, Canvas->ClipX*.58f) * Pop;
    TArray<FString> Words, Lines;
    Caption.ParseIntoArrayWS(Words);
    FString Line;
    float Width = 0, LineH = 0, MaxLine = 0;
    for (const FString& Word : Words) {
        const FString Next = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
        GetTextSize(Next, Width, LineH, Font, Scale);
        if (!Line.IsEmpty() && Width > MaxWidth) { Lines.Add(Line); Line = Word; }
        else Line = Next;
    }
    if (!Line.IsEmpty()) Lines.Add(Line);
    GetTextSize(TEXT("Ag"), Width, LineH, Font, Scale);
    for (const FString& Row : Lines) {
        float H;
        GetTextSize(Row,Width,H,Font,Scale);
        MaxLine=FMath::Max(MaxLine,Width);
    }
    const float Pad = 12.f*Unit*Pop, W = MaxLine+2*Pad, H = Lines.Num()*LineH+2*Pad;
    const float Gap = 58.f*Unit;
    float X = Head.X + Gap;
    if (X + W > Canvas->ClipX-8) X=Head.X-Gap-W;
    X=FMath::Clamp(X,8.f,FMath::Max(8.f,Canvas->ClipX-W-8));
    const float Y=FMath::Clamp(float(Head.Y)-H*.5f,8.f,FMath::Max(8.f,Canvas->ClipY-H-8));
    DrawRect(FLinearColor(0,0,0,.18f),X+Unit,Y+2*Unit,W,H);
    DrawRect(FLinearColor::White,X,Y,W,H);
    for (int32 I=0; I<Lines.Num(); ++I)
        DrawText(Lines[I],FLinearColor(.018f,.018f,.022f),X+Pad,Y+Pad+I*LineH,Font,Scale);
}

void ARoomDirector::Rehearse(){
    if(!RehearsalVoice||RehearsalCues.IsEmpty()||Time-RehearsalStart<RehearsalVoice->GetDuration()+.2f)return;
    RehearsalStart=Time;
    UGameplayStatics::PlaySound2D(this,RehearsalVoice);
    Respond();Message(TEXT("Local voice rehearsal"));
}
void ARoomDirector::Gesture(FName Key){
    auto* Found=Motions.Find(Key);if(!Found||!Found->Get())return;
    if(State==EPosture::Standing){Play(Key);Hold=FMath::Max(Hold,(*Found)->GetPlayLength()+.3f);}
    else if(State==EPosture::Walking||State==EPosture::Seated){
        UpperAction=Key;GestureAge=0;UpperEnd=Time+(*Found)->GetPlayLength();
        UE_LOG(LogTemp,Display,TEXT("Danielle upper gesture %s"),*Key.ToString());
    }
}
void ARoomDirector::Showcase(){
    // A silent performance pass through the same motion roles and state transitions used in play.
    if(ProofBeat==0&&Time>4.8f){Gesture(TEXT("sleeve"));++ProofBeat;}
    else if(ProofBeat==1&&Time>12.7f){Gesture(TEXT("open"));++ProofBeat;}
    else if(ProofBeat==2&&Time>18.8f){Walk(true);++ProofBeat;}
    else if(ProofBeat==3&&State==EPosture::Seated){Gesture(TEXT("relief"));++ProofBeat;}
    else if(ProofBeat==4&&State==EPosture::Seated&&Time>36.0f){Stand();++ProofBeat;}
    else if(ProofBeat==5&&State==EPosture::Standing){Gesture(TEXT("approve"));++ProofBeat;}
    else if(ProofBeat==6&&Time>47.3f){Walk(false);++ProofBeat;}
    else if(ProofBeat==7&&State==EPosture::Walking){Gesture(TEXT("talk"));++ProofBeat;}
    else if(ProofBeat==8&&Time>53.f&&State==EPosture::Standing){Gesture(TEXT("bye"));++ProofBeat;}
}
void ARoomDirector::ApplyExpression(float Dt){
    const float T=Time-RehearsalStart;
    bool Proof=RehearsalVoice&&T>=0&&T<RehearsalVoice->GetDuration();
    if(Proof)Speaking=.2f;
    TMap<FName,float> Target=Face->Controls;
    // Start each solve from this frame's blink, jaw and conversational baseline.
    auto Add=[&](FName Key,float Weight){
        if(const FLiveFacePreset* Preset=FacialLibrary.Find(Key))
            for(const auto& P:Preset->Curves)Target.FindOrAdd(P.Key)=FMath::Clamp(Target.FindRef(P.Key)+P.Value*Weight,0.f,1.f);
    };
    Add(Time<EmotionUntil?Emotion:(Attentive>.1f?FName(TEXT("Surprise-01_Alertness")):FName(TEXT("Joy-01_Satisfaction"))),Time<EmotionUntil?.46f:.16f);
    if(Proof){
        static const FName Visemes[]={TEXT("00_Neutral"),TEXT("08_Ah"),TEXT("07_Aa"),TEXT("09_Oh"),TEXT("06_Eh"),TEXT("17_Rr"),TEXT("03_Ee"),TEXT("11_Oo"),TEXT("10_Or"),TEXT("05_Ay"),TEXT("10_Or"),TEXT("05_Ay"),TEXT("08_Ah"),TEXT("17_Rr"),TEXT("23_Tongue_LNTDS"),TEXT("04_Ih"),TEXT("14_ChJjSh"),TEXT("24_Tongue_Th"),TEXT("20_FV"),TEXT("23_Tongue_LNTDS"),TEXT("25_Tongue_KGY"),TEXT("22_MBP")};
        int32 I=0;while(I+1<RehearsalCues.Num()&&RehearsalCues[I+1].X<T)++I;
        auto Cue=[&](int32 N){return Visemes[FMath::Clamp(FMath::RoundToInt(RehearsalCues[N].Y),0,21)];};
        float A=FMath::Clamp(float((T-RehearsalCues[I].X)/.065),0.f,1.f);
        if(I>0)Add(Cue(I-1),.77f*(1-A));Add(Cue(I),.77f*A);
    }else if(Jaw>.03f){
        Add(TEXT("08_Ah"),Jaw*.32f);Add(TEXT("11_Oo"),Round*.37f);Add(TEXT("03_Ee"),Wide*.21f);Add(TEXT("14_ChJjSh"),Hiss*.43f);
    }
    Face->Controls=MoveTemp(Target);
    if(DialogueProof && GFrameCounter%12==0 && Proof){
        USkeletalMeshComponent* M=Face->GetSkelMeshComponent();
        if(M&&M->DoesSocketExist(TEXT("FACIAL_C_Jaw")))
            UE_LOG(LogTemp, Display, TEXT("Danielle face t=%.2f jaw=%.3f bone=%.2f"),T,Face->Controls.FindRef(TEXT("CTRL_expressions_jawOpen")),M->GetSocketTransform(TEXT("FACIAL_C_Jaw"),RTS_ParentBoneSpace).GetRotation().Rotator().Yaw);
    }
    const bool Authored=Time<UpperEnd;
    const bool Overlay=(State==EPosture::Walking||State==EPosture::Seated)&&(Speaking>.01f||Authored);
    Body->GestureWeight=FMath::FInterpTo(Body->GestureWeight,Overlay?(State==EPosture::Seated?.63f:.32f):0.f,Dt,3.5f);
    const FName SpeakingGesture=State==EPosture::Seated&&Motions.Contains(TEXT("seatedTalk"))?TEXT("seatedTalk"):TEXT("explain");
    if(const auto* Clip=Motions.Find(Authored?UpperAction:SpeakingGesture)){
        Body->Gesture=*Clip;GestureAge=Overlay?GestureAge+Dt:0;
        if(Body->Gesture)Body->GestureTime=FMath::Fmod(GestureAge,Body->Gesture->GetPlayLength());
    }
}
void ARoomDirector::EndPlay(const EEndPlayReason::Type Reason){
#if WITH_EDITOR
    if(SpeechPlayback)SpeechPlayback->Stop();
    SpeechPlayback.Reset();
#endif
    if(VoiceProc.IsValid()){FPlatformProcess::TerminateProc(VoiceProc,true);FPlatformProcess::CloseProc(VoiceProc);}
    if(Socket){Socket->Close();ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);Socket=nullptr;}
    Super::EndPlay(Reason);
}

