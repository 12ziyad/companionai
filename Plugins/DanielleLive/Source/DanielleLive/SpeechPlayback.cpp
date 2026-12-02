#include "SpeechPlayback.h"
#if WITH_EDITOR
#include "Kismet/GameplayStatics.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "Serialization/JsonWriter.h"

using namespace UE::MetaHuman::Pipeline;
namespace { constexpr int32 Samples=480, BytesPerFrame=Samples*2, Lookahead=4; }

bool FDanielleSpeechPlayback::Initialize()
{
    Solver.Pins[0].Address=TEXT("Audio");
    Solver.Pins[1].Address=TEXT("Face");
    Solver.SetLookahead(Lookahead*20);
    if(FParse::Param(FCommandLine::Get(),TEXT("DanielleVoiceCurveCapture")))
        Capture.Reset(IFileManager::Get().CreateFileWriter(*(FPaths::ProjectSavedDir()/TEXT("DanielleVoiceCapture.jsonl"))));
    return Solver.LoadModels();
}
void FDanielleSpeechPlayback::Stop()
{
    if(Player.IsValid())Player->Stop();
    Player.Reset(); Wave.Reset(); Pending.Reset(); Ready.Reset();
    First=Total=Expected=0; PlayStart=0; Primed=Ending=false;
    SpeechFloor=.025f; Accent=0;
}
bool FDanielleSpeechPlayback::Push(UObject* World,const TArray<uint8>& Bytes,int32 Index)
{
    if(Bytes.Num()!=BytesPerFrame||Index<0)return false;
    if(Index<Expected)return true;
    if(Index!=Expected || Ready.Num()>150)Stop();
    Expected=Index+1;
    Ending=false;
    auto Data=MakeShared<FPipelineData>();
    if(!Wave.IsValid()){
        FrameOrigin=Index;
        if(!Solver.Start(Data))return false;
        Wave.Reset(NewObject<USoundWaveProcedural>());
        Wave->SetSampleRate(24000); Wave->NumChannels=1;
        Wave->Duration=INDEFINITELY_LOOPING_DURATION; Wave->SoundGroup=SOUNDGROUP_Voice;
        Player.Reset(UGameplayStatics::CreateSound2D(World,Wave.Get(),1,1,0,nullptr,false,false));
        if(!Player.IsValid()){Stop();return false;}
    }
    FAudioDataType Input;
    Input.NumSamples=320; Input.NumChannels=1; Input.SampleRate=16000;
    Input.Data.SetNumUninitialized(320);
    const int16* PCM=reinterpret_cast<const int16*>(Bytes.GetData());
    for(int32 j=0;j<160;++j){
        // Three 24 kHz samples cover the same interval as two solver samples.
        Input.Data[2*j]=(2.f*PCM[3*j]+PCM[3*j+1])/(3*32768.f);
        Input.Data[2*j+1]=(PCM[3*j+1]+2.f*PCM[3*j+2])/(3*32768.f);
    }
    Data->SetData<FAudioDataType>(TEXT("Audio"),MoveTemp(Input));
    if(!Solver.Process(Data))return false;
    Pending.Add(Bytes);
    if(Pending.Num()<=Lookahead)return true;
    auto& Frame=Ready.AddDefaulted_GetRef();
    for(const auto& Pair:Data->GetData<FFrameAnimationData>(TEXT("Face")).AnimationData){
        // Keep independent eye targeting and spontaneous blinks.
        if(Pair.Key.Contains(TEXT("eyeLook"))||Pair.Key.Contains(TEXT("eyeBlink")))continue;
        Frame.Curves.Add(FName(*Pair.Key),Pair.Value);
    }
    const auto& Matched=Pending[0];
    const int16* Audio=reinterpret_cast<const int16*>(Matched.GetData());
    float Energy=0;
    for(int32 i=0;i<Samples;++i)Energy+=FMath::Square(Audio[i]/32768.f);
    Frame.Level=FMath::Sqrt(Energy/Samples);
    // Emphasized syllables lift the brows gently across several frames.
    const float Stress=FMath::Clamp((Frame.Level-SpeechFloor)*2.f,0.f,.20f);
    Accent=FMath::Lerp(Accent,Stress,Stress>Accent?.35f:.13f);
    SpeechFloor=FMath::Lerp(SpeechFloor,Frame.Level,.045f);
    for(FName Brow:{FName(TEXT("CTRL_expressions_browRaiseInL")),FName(TEXT("CTRL_expressions_browRaiseInR"))})
        Frame.Curves.FindOrAdd(Brow)=FMath::Min(1.f,Frame.Curves.FindRef(Brow)+Accent);
    if(Capture){
        FString Row;
        auto Writer=TJsonWriterFactory<TCHAR,TCondensedJsonPrintPolicy<TCHAR>>::Create(&Row);
        Writer->WriteObjectStart();
        Writer->WriteValue(TEXT("index"),Index-Lookahead);
        Writer->WriteObjectStart(TEXT("curves"));
        for(const auto& Pair:Frame.Curves)
            if(Pair.Value!=0.f)Writer->WriteValue(Pair.Key.ToString(),Pair.Value);
        Writer->WriteObjectEnd();Writer->WriteObjectEnd();Writer->Close();
        Row.AppendChar('\n');
        FTCHARToUTF8 Utf8(*Row);
        Capture->Serialize((void*)Utf8.Get(),Utf8.Length());
        Capture->Flush();
    }
    Wave->QueueAudio(Matched.GetData(),Matched.Num());
    Pending.RemoveAt(0,1,EAllowShrinking::No); ++Total;
    return true;
}
bool FDanielleSpeechPlayback::Present(TMap<FName,float>& Face,float& Level)
{
    if(Ready.IsEmpty()||!Wave.IsValid()||!Player.IsValid())return false;
    if(!PlayStart && Total<5)return false;
    const double Now=FPlatformTime::Seconds();
    const int32 Pulled=Total*Samples-Wave->GetAvailableAudioByteCount()/2;
    if(Primed && !PlayStart){Player->Play(); PlayStart=Now;}
    const double Clock=PlayStart?(Now-PlayStart)*24000.:0.;
    if(Ending && Pulled>=Total*Samples && Clock>=Total*Samples){Stop();return false;}
    const int32 At=FMath::Clamp(FMath::FloorToInt(FMath::Min(Clock,double(Pulled))/Samples),First,Total-1);
    if(At>First){Ready.RemoveAt(0,At-First,EAllowShrinking::No);First=At;}
    for(const auto& Value:Ready[0].Curves){
        const float Base=Value.Key.ToString().Contains(TEXT("brow"))?Face.FindRef(Value.Key):0.f;
        Face.Add(Value.Key,FMath::Clamp(Base+Value.Value,0.f,1.f));
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("DanielleVoiceCheck"))){
        UE_LOG(LogTemp,Display,TEXT("Speech check frame=%d pulled=%d rms=%.4f jaw=%.4f brow=%.4f"),
            At,Pulled,Ready[0].Level,Face.FindRef(TEXT("CTRL_expressions_jawOpen")),Face.FindRef(TEXT("CTRL_expressions_browRaiseInL")));
    }
    Level=Ready[0].Level; Primed=true;
    return true;
}
#endif
