#include "AshFarmFoley.h"
#include "FoleyBank.h"
#include "Components/AudioComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWave.h"

namespace AshFoley
{
    static FSoftObjectPath Asset(const TCHAR* Cue)
    {
        return FSoftObjectPath(FString::Printf(TEXT("/Game/0_/Audio/Foley/S_%s.S_%s"), Cue, Cue));
    }
}

void UAshFarmFoley::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    if (!World.IsGameWorld() || !World.AllowAudioPlayback() || World.GetNetMode()==NM_DedicatedServer ||
        UGameplayStatics::GetCurrentLevelName(&World,true)!=TEXT("Main")) return;
    // Hands and cabinets, vehicle shutdown, defensive weapons, distant rocket impact.
    for (const FVector2D Range : {FVector2D(220,1800), FVector2D(450,3200),
                                 FVector2D(350,5500), FVector2D(700,12500)})
    {
        auto* Profile=NewObject<USoundAttenuation>(this);
        auto& Shape=Profile->Attenuation;
        Shape.bSpatialize=true;
        Shape.bAttenuate=true;
        Shape.AttenuationShapeExtents=FVector(Range.X,0,0);
        Shape.FalloffDistance=Range.Y-Range.X;
        Profiles.Add(Profile);
    }
    TArray<FSoftObjectPath> Paths;
    for (auto* Name : AshFoley::Names) Paths.Add(AshFoley::Asset(Name));
    Library=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths),
        FStreamableDelegate::CreateUObject(this,&UAshFarmFoley::Resolve),FStreamableManager::AsyncLoadHighPriority);
}

void UAshFarmFoley::Resolve()
{
    for (auto* Name : AshFoley::Names)
    {
        auto* Wave=Cast<USoundWave>(AshFoley::Asset(Name).ResolveObject());
        if (Wave) Sounds.Add(FName(Name),Wave);
        else UE_LOG(LogTemp,Warning,TEXT("Missing gameplay sound %s"),Name);
    }
}

void UAshFarmFoley::Deinitialize()
{
    if (Motor.IsValid()) Motor->Stop();
    if (Library) Library->CancelHandle();
    Library.Reset();
    Sounds.Reset();
    Profiles.Reset();
    Super::Deinitialize();
}

bool UAshFarmFoley::IsReady() const
{
    return Sounds.Num()==UE_ARRAY_COUNT(AshFoley::Names);
}

FName UAshFarmFoley::GetEngineCue() const
{
    return Motor.IsValid() && Motor->IsPlaying() ? EngineCue : NAME_None;
}

UAshFarmFoley* UAshFarmFoley::Find(const UObject* Context)
{
    UWorld* World=IsValid(Context) ? Context->GetWorld() : nullptr;
    return World ? World->GetSubsystem<UAshFarmFoley>() : nullptr;
}

UAudioComponent* UAshFarmFoley::Play(const UObject* Context,FName Cue,float Gain,float Pitch)
{
    auto* Audio=Find(Context);
    return Audio ? Audio->Trigger(Cue,nullptr,Gain,Pitch) : nullptr;
}

UAudioComponent* UAshFarmFoley::At(const UObject* Context,FName Cue,FVector Position,float Gain,float Pitch)
{
    auto* Audio=Find(Context);
    return Audio ? Audio->Trigger(Cue,&Position,Gain,Pitch) : nullptr;
}

UAudioComponent* UAshFarmFoley::Trigger(FName Cue,const FVector* Position,float Gain,float Pitch)
{
    auto* Sound=Sounds.FindRef(Cue).Get();
    if (!Sound || Sound->bLooping || Gain<=0.f) return nullptr;
    const bool bBeam=Cue=="TurretBeam";
    const bool bTurret=bBeam || Cue=="TurretFire";
    if (bTurret)
    {
        // Keep staggered tower fire readable and leave headroom for the player's weapon.
        if (GetWorld()->GetAudioTimeSeconds()-LastTurret[bBeam ? 1 : 0]<.036) return nullptr;
        Turrets.RemoveAll([](const TWeakObjectPtr<UAudioComponent>& C) { return !C.IsValid() || !C->IsPlaying(); });
        if (Turrets.Num()>=5) return nullptr;
    }
    UAudioComponent* Player=nullptr;
    if (Position)
    {
        const int32 Profile=Cue=="RocketBlast" ? 3 : bTurret ? 2 : Cue.ToString().EndsWith(TEXT("Stop")) ? 1 : 0;
        Player=UGameplayStatics::SpawnSoundAtLocation(this,Sound,*Position,FRotator::ZeroRotator,
                                                     Gain,Pitch,0.f,Profiles[Profile]);
    }
    else Player=UGameplayStatics::SpawnSound2D(this,Sound,Gain,Pitch);
    if (Player)
    {
        ++Counts.FindOrAdd(Cue);
        if (bTurret)
        {
            LastTurret[bBeam ? 1 : 0]=GetWorld()->GetAudioTimeSeconds();
            Turrets.Add(Player);
        }
    }
    return Player;
}

void UAshFarmFoley::Engine(AActor* Vehicle,FName Loop,float Gain,float Pitch)
{
    auto* Audio=Find(Vehicle);
    if (!Audio || (Loop.IsNone() && Audio->DriverVehicle!=Vehicle)) return;
    auto* Component=Audio->Motor.Get();
    if (Component && (Audio->DriverVehicle!=Vehicle || Audio->EngineCue!=Loop))
    {
        Component->FadeOut(.18f,0.f);
        Audio->Motor.Reset();
        Audio->DriverVehicle.Reset();
        Audio->EngineCue=NAME_None;
        Component=nullptr;
    }
    if (Loop.IsNone()) return;
    if (!Component)
    {
        auto* Sound=Audio->Sounds.FindRef(Loop).Get();
        if (!Sound || !Sound->bLooping) return;
        Component=UGameplayStatics::CreateSound2D(Vehicle,Sound,Gain,Pitch);
        if (!Component) return;
        Audio->DriverVehicle=Vehicle;
        Audio->Motor=Component;
        Audio->EngineCue=Loop;
        Component->FadeIn(.23f);
        ++Audio->Counts.FindOrAdd(Loop);
        return;
    }
    Component->SetVolumeMultiplier(Gain);
    Component->SetPitchMultiplier(Pitch);
}
