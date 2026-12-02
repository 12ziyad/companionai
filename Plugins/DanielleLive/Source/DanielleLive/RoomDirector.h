#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/HUD.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/PlatformProcess.h"
#include "RoomDirector.generated.h"
class ULivePose;
class UAnimSequence;
class ACameraActor;
class FSocket;
class USoundBase;
class FDanielleSpeechPlayback;
UCLASS()
class DANIELLELIVE_API ADanielleCaptionHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void DrawHUD() override;
    FString Caption;
    FVector Anchor = FVector::ZeroVector;
    float PopupAge = 0;
};
UCLASS()
class DANIELLELIVE_API ARoomGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ARoomGameMode(){DefaultPawnClass=nullptr; HUDClass=ADanielleCaptionHUD::StaticClass();}
};
USTRUCT()
struct FLiveFacePreset
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere) TMap<FName,float> Curves;
};
UCLASS()
class DANIELLELIVE_API ARoomDirector : public AActor
{
    GENERATED_BODY()
public:
    ARoomDirector();
    UPROPERTY(EditInstanceOnly) TObjectPtr<AActor> Danielle;
    UPROPERTY(EditInstanceOnly) TObjectPtr<ACameraActor> Camera;
    UPROPERTY(EditInstanceOnly) TMap<FName,TObjectPtr<UAnimSequence>> Motions;
    // Cumulative centimetres travelled during one authored walk clip, sampled at equal intervals.
    UPROPERTY(EditInstanceOnly) TArray<float> WalkDistanceSamples;
    UPROPERTY(EditInstanceOnly) FVector ChairApproach;
    UPROPERTY(EditInstanceOnly) TMap<FName,FLiveFacePreset> FacialLibrary;
    UPROPERTY(EditInstanceOnly) TObjectPtr<USoundBase> RehearsalVoice;
    UPROPERTY(EditInstanceOnly) TArray<FVector2D> RehearsalCues;
    virtual void Tick(float Dt) override;
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
    enum class EPosture {Standing, Pivoting, Walking, TurningToSit, SittingDown, Seated, Rising};
    EPosture State=EPosture::Standing;
    UPROPERTY(Transient) TObjectPtr<ULivePose> Body;
    UPROPERTY(Transient) TObjectPtr<ULivePose> Face;
    TWeakObjectPtr<APlayerController> Viewer;
    FName Motion;
    FName Emotion=TEXT("Joy-01_Satisfaction");
    FQuat RestHeadRotation=FQuat::Identity;
    FVector2D EyeAim=FVector2D::ZeroVector;
    float LeftEyeSign=1.f, SeriousUntil=-1.f;
    int32 ListeningTurns=0;
    float EmotionUntil=0, RehearsalStart=-100, GestureAge=0;
    bool DialogueProof=false;
    bool FullBodyProof=false, PivotAtChair=false, CameraReady=false;
    bool TurningToListen=false;
    float PivotStartYaw=0, PivotAmount=0, FramingCloseUntil=-10, NextClose=0;
    int32 ProofBeat=0;
    bool SilentShowcase=false;
    float NextAmbient=6.f, UpperEnd=0.f;
    int32 Variation=0;
    FName UpperAction=TEXT("explain");
    FVector CameraFocus=FVector::ZeroVector;
    float MinHeadroom=1, MinFootroom=1,MaxHeadRate=0;
    FQuat LastHead=FQuat::Identity;
    int32 MeasuredFrames=0;
    float Time=0, Age=0, PreviousSpeed=1, Speed=1, Hold=2, Attentive=0, Speaking=0;
    float LastVoice=0, Jaw=0, Round=0, Wide=0, Hiss=0, BlinkAt=2, BlinkAge=2, Smile=0;
    float BlendDuration=.38f, StartTime=0;
    int32 Serial=0, Visits=0;
    FVector Goal,Home;
    bool ToChair=false,Demo=false,VoiceEverConnected=false;
    FSocket* Socket=nullptr;
    FProcHandle VoiceProc;
    TSharedPtr<FDanielleSpeechPlayback> SpeechPlayback;
    void Play(FName Key,float Rate=1.f,float Offset=0);
    void Walk(bool bChair);
    float WalkDistanceAt(float AnimationTime, float ClipLength) const;
    void StartTurn(float DesiredYaw,bool AtChair);
    void Stand();
    void Listen();
    void Respond();
    void ToggleVoice();
    void ReceiveVoice();
    TMap<int32,FString> CaptionCues;
    FString DisplayCaption;
    int32 LastCaptionFrame = INDEX_NONE;
    float PopupAge = 0;
    void UpdateCaption(int32 Frame, float Dt);
    void Perform(float Dt);
    void Frame(float Dt);
    void Rehearse();
    void Gesture(FName Key);
    void Showcase();
    void ApplyExpression(float Dt);
    void Message(const FString& Text);
};

