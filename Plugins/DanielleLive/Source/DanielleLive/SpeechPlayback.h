#pragma once
#if WITH_EDITOR
#include "CoreMinimal.h"
#include "Nodes/RealtimeSpeechToAnimNode.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"

// Each pose and its 20 ms of audio occupy the same slot in the playback timeline.
class FDanielleSpeechPlayback
{
public:
    bool Initialize();
    bool Push(UObject* World, const TArray<uint8>& Bytes, int32 Index);
    bool Present(TMap<FName,float>& Face, float& Level);
    int32 PlaybackFrame() const { return PlayStart ? FrameOrigin + First : INDEX_NONE; }
    void Finish(){Ending=true;}
    void Stop();
private:
    struct FFrame { TMap<FName,float> Curves; float Level=0; };
    UE::MetaHuman::Pipeline::FRealtimeSpeechToAnimNode Solver{TEXT("DanielleSpeech")};
    TStrongObjectPtr<USoundWaveProcedural> Wave;
    TStrongObjectPtr<UAudioComponent> Player;
    TArray<TArray<uint8>> Pending;
    TArray<FFrame> Ready;
    TUniquePtr<FArchive> Capture;
    int32 FrameOrigin=0;
    int32 First=0, Total=0, Expected=0;
    double PlayStart=0;
    float SpeechFloor=.025f, Accent=0;
    bool Primed=false,Ending=false;
};
#endif
