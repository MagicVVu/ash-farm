#include "AshFarmAudio.h"
#include "MonsterCalls.h"
#include "ScoreRegions.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace AshCalls
{
    constexpr float Radius[] = { 4650.f, 6800.f, 15800.f };
    constexpr float Near[] = { 420.f, 700.f, 1950.f };
    constexpr int32 Limit = 4;

    struct FTrack
    {
        TWeakObjectPtr<UAudioComponent> Player;
        float Weight = 0.f;
        float Gain = 0.f;

        void Fade(UWorld* World, USoundWave* Wave, float Target, float Dt, float Volume)
        {
            if (!Wave) return;
            Weight = FMath::FInterpConstantTo(Weight, Target, Dt, .42f);
            UAudioComponent* Component = Player.Get();
            if (Weight <= 0.f)
            {
                if (Component) Component->FadeOut(.12f, 0.f);
                Player.Reset();
                return;
            }
            const float Next = FMath::Sqrt(Weight) * Volume;
            if (!Component)
            {
                Component = UGameplayStatics::CreateSound2D(World, Wave);
                if (!Component) return;
                Player = Component;
                Component->FadeIn(.12f, Next);
                Gain = Next;
                return;
            }
            if (!FMath::IsNearlyEqual(Next, Gain, .0001f))
            {
                Component->AdjustVolume(.12f, Next);
                Gain = Next;
            }
        }

        float Audible() const { return Player.IsValid() && Player->IsPlaying() ? Weight : 0.f; }
    };

    struct FCall
    {
        TWeakObjectPtr<AActor> Source;
        TWeakObjectPtr<UAudioComponent> Player;
        FVector Offset;
        ECue Cue;
    };
}

struct FAshSoundscape
{
    TSharedPtr<FStreamableHandle> Library;
    TArray<FSoftObjectPath> Paths;
    TArray<USoundWave*> Waves; // Library keeps the resolved assets alive.
    AshCalls::FTrack City, Basin;
    TMap<TWeakObjectPtr<AActor>, AshCalls::FMemory> Memory;
    AshCalls::FBudget Budget[3];
    TArray<AshCalls::FCall> Active;
    FRandomStream Random;
    FVector Listener = FVector::ZeroVector;
    int32 Counts[3] = {};
    double LastMix = -1., NextSweep = 0., DuckUntil = 0.;
    float Duck = 1.f;
    bool bReady = false;

    bool Loaded()
    {
        if (!Waves.IsEmpty()) return true;
        if (!Library || !Library->HasLoadCompleted()) return false;
        for (const auto& Path : Paths)
        {
            auto* Wave = Cast<USoundWave>(Path.ResolveObject());
            if (!Wave) UE_LOG(LogTemp, Warning, TEXT("Ash Farm audio asset unavailable: %s"), *Path.ToString());
            Waves.Add(Wave);
        }
        return true;
    }

    void Prune()
    {
        Active.RemoveAll([](const AshCalls::FCall& Call)
        {
            return !Call.Player.IsValid() || !Call.Player->IsPlaying();
        });
    }
};

void UAshFarmAudio::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (!World.IsGameWorld() || !World.AllowAudioPlayback() || World.GetNetMode()==NM_DedicatedServer ||
        UGameplayStatics::GetCurrentLevelName(&World,true)!=TEXT("Main")) return;

    Mix = MakeShared<FAshSoundscape>();
    Mix->Random.Initialize(int32(FPlatformTime::Cycles()));
    auto Add = [&](const FString& Id)
    {
        Mix->Paths.Emplace(TEXT("/Game/0_/Audio/S_")+Id+TEXT(".S_")+Id);
    };
    Add(TEXT("CityScore"));
    Add(TEXT("BasinScore"));
    for (const TCHAR* Family : { TEXT("Infected"), TEXT("Beast"), TEXT("Colossus") })
    {
        for (const TCHAR* Cue : { TEXT("Alert"), TEXT("Roar"), TEXT("Death") })
            Add(FString(Family)+Cue);
        const int32 Index = Falloff.Num();
        auto* Settings = NewObject<USoundAttenuation>(this);
        auto& Shape = Settings->Attenuation;
        Shape.bSpatialize = true;
        Shape.bAttenuate = true;
        Shape.AttenuationShapeExtents = FVector(AshCalls::Near[Index],0,0);
        Shape.FalloffDistance = AshCalls::Radius[Index]-AshCalls::Near[Index];
        Falloff.Add(Settings);
    }
    // The first nearby sighting may happen while level art is still streaming.
    Mix->Library = UAssetManager::GetStreamableManager().RequestAsyncLoad(
        Mix->Paths, FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
}

void UAshFarmAudio::Deinitialize()
{
    if (Mix)
    {
        for (const auto& Voice : Mix->Active)
            if (Voice.Player.IsValid()) Voice.Player->Stop();
        if (Mix->Basin.Player.IsValid()) Mix->Basin.Player->Stop();
        if (Mix->City.Player.IsValid()) Mix->City.Player->Stop();
        Mix.Reset();
    }
    Falloff.Reset();
    Super::Deinitialize();
}

TStatId UAshFarmAudio::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UAshFarmAudio,STATGROUP_Tickables);
}

void UAshFarmAudio::Tick(float Seconds)
{
    if (!Mix || !Mix->Loaded()) return;
    UWorld* World = GetWorld();
    const double Now = World->GetAudioTimeSeconds();
    if (Now-Mix->LastMix < .075) return;
    // Streaming can stall the game thread while the mixer keeps advancing.
    // Account for elapsed audio time even on the first drive into a new district.
    const float Dt = Mix->LastMix < 0. ? 0.f : float(Now-Mix->LastMix);
    Mix->LastMix = Now;
    const auto* PC = World->GetFirstPlayerController();
    Mix->bReady = PC && PC->GetPawn();
    AshScore::FBlend Target;
    if (Mix->bReady)
    {
        FVector Front, Right;
        PC->GetAudioListenerPosition(Mix->Listener, Front, Right);
        Target = AshScore::Mix(PC->GetPawn()->GetActorLocation());
    }
    Mix->Duck = FMath::FInterpConstantTo(Mix->Duck, Now<Mix->DuckUntil ? .72f : 1.f, Dt,
                                        Now<Mix->DuckUntil ? 2.f : .29f);
    Mix->City.Fade(World, Mix->Waves[0], Target.City, Dt, .29f*Mix->Duck);
    Mix->Basin.Fade(World, Mix->Waves[1], Target.Basin, Dt, .29f*Mix->Duck);
    Mix->Prune();
    for (auto& Call : Mix->Active)
        if (Call.Cue!=AshCalls::ECue::Death && Call.Source.IsValid())
            Call.Player->SetWorldLocation(Call.Source->GetActorLocation()+Call.Offset);
    if (Now >= Mix->NextSweep)
    {
        Mix->NextSweep = Now+4.;
        for (auto It=Mix->Memory.CreateIterator(); It; ++It)
        {
            if (!It.Key().IsValid() || Now-It.Value().HeardFrom>35.) It.RemoveCurrent();
        }
    }
}

void UAshFarmAudio::Observe(AActor* Source, EMonsterVoice Kind, bool bDetected, float Pitch, FVector Offset)
{
    Emit(Source,Kind,bDetected,false,Pitch,Offset);
}

void UAshFarmAudio::Death(AActor* Source, EMonsterVoice Kind, float Pitch, FVector Offset)
{
    Emit(Source,Kind,false,true,Pitch,Offset);
}

void UAshFarmAudio::Emit(AActor* Source, EMonsterVoice Kind, bool bDetected, bool bDied, float Pitch, FVector Offset)
{
    using namespace AshCalls;
    UWorld* World = IsValid(Source) ? Source->GetWorld() : nullptr;
    auto* Audio = World ? World->GetSubsystem<UAshFarmAudio>() : nullptr;
    if (!Audio || !Audio->Mix || !Audio->Mix->bReady) return;
    FAshSoundscape& State = *Audio->Mix;
    const int32 Family = int32(Kind);
    const FVector Point = Source->GetActorLocation()+Offset;
    if (bDied) State.Memory.Remove(Source);
    if (FVector::DistSquared(Point,State.Listener) >= FMath::Square(Radius[Family])) return;
    const double Now = World->GetAudioTimeSeconds();
    const ECue Cue = bDied ? ECue::Death : State.Memory.FindOrAdd(Source).Update(Now,bDetected,State.Random);
    if (Cue==ECue::None && Family==int32(EMonsterVoice::Infected)) return;
    // Stop a dying creature's unfinished cry even when another death has the mix slot.
    for (auto& Call : State.Active)
    {
        if (Call.Source!=Source || Call.Cue==ECue::Death || !Call.Player.IsValid()) continue;
        Call.Offset = Offset;
        if (bDied || (Cue==ECue::Alert && Call.Cue==ECue::Roar)) Call.Player->Stop();
        else return;
    }
    if (!State.Budget[Family].Allow(Cue, Now)) return;
    State.Prune();
    if (State.Active.Num()>=Limit)
    {
        if (!bDied) return;
        const int32 Replace = State.Active.IndexOfByPredicate([](const FCall& C) { return C.Cue!=ECue::Death; });
        if (Replace==INDEX_NONE) return;
        State.Active[Replace].Player->Stop();
        State.Active.RemoveAt(Replace);
    }
    const int32 Index = int32(Cue);
    USoundWave* Sound = State.Waves[2+Family*3+Index];
    if (!Sound) return;
    const float Gain = (Cue==ECue::Roar ? .43f : .68f) * (Family==2 ? 1.15f : 1.f);
    const float Tone = Pitch*State.Random.FRandRange(.945f,1.055f);
    auto* Player = UGameplayStatics::SpawnSoundAtLocation(World,Sound,Point,FRotator::ZeroRotator,
                                                        Gain,Tone,0.f,Audio->Falloff[Family]);
    if (!Player) return;
    State.Active.Add(FCall{ Source, Player, Offset, Cue });
    ++State.Counts[Index];
    if (Cue!=ECue::Roar || Family==2)
        State.DuckUntil = FMath::Max(State.DuckUntil, Now+FMath::Min(3.f,Sound->Duration/Tone));
}

FString UAshFarmAudio::GetMixSnapshot() const
{
    if (!Mix) return TEXT("disabled");
    return FString::Printf(TEXT("city=%.3f basin=%.3f alerts=%d roars=%d deaths=%d active=%d ready=%d"),
        Mix->City.Audible(),Mix->Basin.Audible(),Mix->Counts[0],Mix->Counts[1],Mix->Counts[2],Mix->Active.Num(),
        Mix->bReady && !Mix->Waves.Contains(nullptr) ? 1 : 0);
}
