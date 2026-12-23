#include "EclipseBasin.h"
#include "AshFarmAudio.h"
#include "CalderaLayout.h"
#include "EclipseSentry.h"
#include "FarmPlayerController.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

namespace Territory
{
    // One closed path per station. The route generator samples in metres and emits UE cm.
#include "TerritoryPatrols.inl"
#include "TerritoryStations.inl"
    const TCHAR* const Names[]={TEXT("Tidal Filters"),TEXT("Echo Belfry"),TEXT("Prism Lab"),
                               TEXT("Starwatch Post"),TEXT("Quenching Forge"),TEXT("Ash Bellows")};
    const TCHAR* const Creatures[]={TEXT("Lantern Moth"),TEXT("Prism Jelly"),TEXT("Ember Bat")};
    constexpr float SentryPitch[]={1.24f,.89f,1.09f};
    const TCHAR* const Benefit[]={TEXT("Sanctuary counter window +3 s"),TEXT("Observation pads stay lit 2 s longer"),TEXT("Furnace waves move 25% slower")};
    const FLinearColor Tints[]={{.10f,.71f,.82f},{.34f,.23f,1.f},{1.f,.26f,.062f}};
    constexpr float Warning=2.15f;
    constexpr float RingRadius=192.f;

    FVector Path(int32 I, double Elapsed, float Period)
    {
        const double Sample=FMath::Fmod(Elapsed/Period*24.+3.*I,24.);
        const int32 J=FMath::FloorToInt(Sample);
        return FMath::Lerp(Routes[I][J],Routes[I][(J+1)%24],Sample-J);
    }
}

bool AEclipseBasin::StationView(int32 Index, FVector& At, FRotator& View)
{
    if (Index<0 || Index>=6) return false;
    At=Territory::Stands[Index]+FVector(0,0,108);
    View=(Territory::Units[Index]+FVector(0,0,120)-At-FVector(0,0,60)).Rotation();
    return true;
}

bool AEclipseBasin::IsStationActive(int32 Index) const
{
    return Index>=0 && Index<6 && Enabled[Index];
}

int32 AEclipseBasin::GetWatchCount() const
{
    int32 Count=0;
    for (const auto& Patrol:Patrols)
        if (Patrol.Sentinel.IsValid() && !Patrol.Sentinel->IsHidden()) ++Count;
    return Count;
}

void AEclipseBasin::InstallTerritories()
{
    using namespace Territory;
    for (const TCHAR* Name:{TEXT("TerritorySanctum"),TEXT("TerritoryLens"),TEXT("TerritoryForge"),
                           TEXT("DeltaBanks"),TEXT("PrismRidge"),TEXT("SlagFields")})
        Part(Name,FVector::ZeroVector);
    Part(TEXT("TerritoryTrails"),FVector::ZeroVector,false)->SetCastShadow(true);
    for (const TCHAR* Name:{TEXT("SiltWind"),TEXT("LensDust"),TEXT("ForgeEmbers")})
    {
        auto* Dust=Part(Name,FVector::ZeroVector,false);
        Dust->SetBoundsScale(1.22f);
        Dust->SetCullDistance(15300.f);
    }
    ImpactRing=Part(TEXT("Pulse"),FVector::ZeroVector,false,true);
    ImpactRing->SetRelativeScale3D(FVector(RingRadius/260.,RingRadius/260.,1));
    ImpactRing->SetVisibility(false);
    AEclipseSentry::Preload(ResidentMeshes);
    for (int32 I=0; I<6; ++I)
    {
        Switches[I]=Part(TEXT("Votive"),Units[I],true,false,DeskYaw[I]);
        Meters[I]=Part(TEXT("Ward"),Units[I]+FVector(0,0,270),false,true);
        Meters[I]->SetRelativeScale3D(FVector(.46,.46,.58));
        Meters[I]->SetVisibility(false);
        Signals[I]=Lamp(Units[I]+FVector(0,0,167),Tints[I/2],482,1880);
        auto& Patrol=Patrols[I];
        FBox Bounds(ForceInit);
        double Length=0;
        for (int32 J=0; J<24; ++J)
        {
            Bounds+=Routes[I][J];
            Length+=FVector::Distance(Routes[I][J],Routes[I][(J+1)%24]);
        }
        Patrol.Midpoint=Bounds.GetCenter();
        Patrol.Extent=Bounds.GetExtent().Size();
        Patrol.Period=FMath::Max(10.f,static_cast<float>(Length/(I<2?393.:I<4?304.:469.)));
    }
}

int32 AEclipseBasin::NearbyStation(const FVector& P) const
{
    for (int32 I=0; I<6; ++I)
    {
        const auto& At=Territory::Units[I];
        if (FVector::DistSquared2D(P,At)>FMath::Square(290.) || FMath::Abs(P.Z-At.Z)>150.) continue;
        FHitResult Hit;
        const APawn* Pawn=GetWorld()->GetFirstPlayerController()->GetPawn();
        if (!GetWorld()->LineTraceSingleByChannel(Hit,Origin+P+FVector(0,0,48),Origin+At+FVector(0,0,96),
                 ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(StationUse),true,Pawn))
            || Hit.GetComponent()==Switches[I]) return I;
    }
    return INDEX_NONE;
}

void AEclipseBasin::ClearAttack()
{
    Incoming=INDEX_NONE;
    ImpactRing->SetVisibility(false);
    LastAlert=TravelClock;
    NextReadout=0;
}

void AEclipseBasin::Repel(int32 Index)
{
    auto& Patrol=Patrols[Index];
    Patrol.Returns=TravelClock+65.;
    if (AEclipseSentry* Guard=Patrol.Sentinel.Get())
    {
        UAshFarmAudio::Death(Guard,EMonsterVoice::Beast,Territory::SentryPitch[Index/2]);
        Guard->SetActorEnableCollision(false);
        Guard->SetActorHiddenInGame(true);
    }
    if (Incoming==Index) ClearAttack();
    ++Repelled;
    Note(FString::Printf(TEXT("%s repelled    /    Patrol returns in 65 s"),Territory::Creatures[Index/2]),3);
}

bool AEclipseBasin::SentryShot(AActor* HitActor, const FVector& P)
{
    if (!HitActor) return false;
    for (int32 I=0; I<6; ++I)
    {
        if (HitActor!=Patrols[I].Sentinel.Get() || HitActor->IsHidden() ||
            FVector::DistSquared(Origin+P,HitActor->GetActorLocation())>FMath::Square(4200.)) continue;
        Repel(I);
        return true;
    }
    return false;
}

bool AEclipseBasin::UseStation(const FVector& P)
{
    using namespace Territory;
    const int32 I=NearbyStation(P);
    if (I==INDEX_NONE)
    {
        if (Incoming==INDEX_NONE) return false;
        Repel(Incoming);
        return true;
    }
    if (TravelClock<StaggerEnd)
    {
        Note(TEXT("Signal jammed   /   Wait for recovery"),1.2f);
        return true;
    }
    if (I%2)
    {
        Enabled[I]=!Enabled[I];
        if (Incoming!=INDEX_NONE && Incoming/2==I/2) ClearAttack();
        Note(Enabled[I]?TEXT("Beacon active   /   Both patrols recalled. Boss still active."):
                        TEXT("Beacon offline   /   Surviving patrols resume"),3);
    }
    else
    {
        Enabled[I]=true;
        Note(Benefit[I/2],3);
    }
    Signals[I]->SetLightColor(Enabled[I]?FLinearColor(.1f,1,.48f):Tints[I/2]);
    Signals[I]->SetIntensity(Enabled[I]?4900:1880);
    Meters[I]->SetVisibility(Enabled[I]);
    NextReadout=0;
    return true;
}

void AEclipseBasin::AdvancePatrols(AFarmPlayerController* PC, const FVector& P, float Dt)
{
    using namespace Territory;
    TravelClock+=Dt;
    if (P.SizeSquared2D()>FMath::Square(46500.) && Incoming==INDEX_NONE && !GetWatchCount()) return;
    const bool FightingBoss=Fighting() || Courts[0].Active() || Courts[1].Active();
    const bool Walking=!FightingBoss && PC->Exploring() && !PC->IsDriving() && !PC->IsJetpackActive() && !PC->IsIncapacitated();
    const bool Available=Walking && TravelClock-LastAlert>=6. && FVector::Dist2D(P,CalderaLayout::Sanctuary)>2500.
        && FVector::Dist2D(P,FVector(17800,9100,0))>2100. && FVector::Dist2D(P,FVector(-12500,-14500,0))>2100.;
    for (int32 I=0; I<6; ++I)
    {
        auto& Patrol=Patrols[I];
        const int32 Kind=I/2;
        if (Enabled[I] && FVector::DistSquared(P,Units[I])<FMath::Square(4800.))
            Meters[I]->SetRelativeRotation(FRotator(30,TravelClock*67.,0));
        auto* Guard=Patrol.Sentinel.Get();
        const bool Quiet=Enabled[Kind*2+1] || (Kind==0?Seals==0:Courts[Kind-1].Health==0)
            || Patrol.Returns>TravelClock || FightingBoss;
        const bool WasPresent=Guard && !Guard->IsHidden();
        const double Limit=WasPresent?13700.:12000.;
        const bool InRange=!Quiet && FVector::DistSquared(P,Patrol.Midpoint)<FMath::Square(Limit+Patrol.Extent);
        const FVector Here=InRange?Path(I,TravelClock,Patrol.Period):FVector::ZeroVector;
        const double Distance2=FVector::DistSquared(P,Here);
        if (!InRange || Distance2>Limit*Limit)
        {
            if (WasPresent)
            {
                Guard->SetActorEnableCollision(false);
                Guard->SetActorHiddenInGame(true);
            }
            if (I==Incoming) ClearAttack();
            continue;
        }
        if (!Guard)
        {
            Guard=GetWorld()->SpawnActor<AEclipseSentry>(Origin+Here,FRotator::ZeroRotator);
            if (!Guard) continue;
            Guard->Configure(Kind);
            Patrol.Sentinel=Guard;
        }
        if (!WasPresent)
        {
            Guard->SetActorHiddenInGame(false);
            Guard->SetActorEnableCollision(true);
        }
        if (WasPresent && TravelClock<Patrol.NextPose && Incoming!=I) continue;
        Patrol.NextPose=TravelClock+(Distance2>FMath::Square(7000.)?.10:Distance2>FMath::Square(3200.)?.05:0.);
        FVector Direction=Path(I,TravelClock+.4,Patrol.Period)-Path(I,TravelClock-.4+Patrol.Period,Patrol.Period);
        if (Incoming==INDEX_NONE && Available && Distance2<FMath::Square(1250.) &&
            Here.Z>P.Z && Here.Z-P.Z<810. && NearbyStation(P)==INDEX_NONE)
        {
            FHitResult Hit;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(PatrolSight),false,Guard);
            const FVector Eye=Origin+P+FVector(0,0,55);
            if (!GetWorld()->LineTraceSingleByChannel(Hit,Origin+Here,Eye,ECC_Visibility,Query)
                || Hit.GetActor()==PC->GetPawn())
            {
                Incoming=I;
                Lock=P;
                LastAlert=TravelClock;
                NextReadout=0;
                ImpactRing->SetRelativeLocation(P-FVector(0,0,84));
                ImpactRing->SetVisibility(true);
            }
        }
        if (Incoming==I) Direction=Lock-Here;
        FRotator Face=Direction.Rotation();
        Face.Pitch=FMath::Clamp(Face.Pitch,-25.,25.);
        if (WasPresent) Face=FMath::RInterpTo(Guard->GetActorRotation(),Face,Dt,7.f);
        Guard->SetActorLocationAndRotation(Origin+Here,Face);
        Guard->Pose(static_cast<float>(TravelClock+I),I==Incoming?1.f:0.f);
        UAshFarmAudio::Observe(Guard,EMonsterVoice::Beast,I==Incoming,SentryPitch[Kind]);
    }
    if (Incoming!=INDEX_NONE)
    {
        if (!Walking || FVector::Dist2D(P,Lock)>2100.) ClearAttack();
        else if (TravelClock-LastAlert>=Warning)
        {
            if (FVector::Dist2D(P,Lock)<=RingRadius)
            {
                StaggerEnd=TravelClock+4.;
                StrikePlayer(8.f);
                Note(TEXT("Patrol hit   /   Controls jammed for 4 s"),3);
            }
            else Note(TEXT("Evaded patrol pulse"),1.5f);
            ClearAttack();
        }
    }
}

void AEclipseBasin::TerritoryHint(AFarmPlayerController* PC, const FVector& P)
{
    using namespace Territory;
    const int32 I=NearbyStation(P);
    if (I!=INDEX_NONE)
    {
        const TCHAR* Action=I%2?(Enabled[I]?TEXT("Resume patrols"):TEXT("Recall patrols")):
            (Enabled[I]?TEXT("View bonus"):TEXT("Activate support"));
        Display+=FString::Printf(TEXT("\n%s    E    %s"),Names[I],Action);
        if (!(I%2) && Remaining<=0) Display+=TEXT("\n")+FString(Benefit[I/2]);
        if (StaggerEnd>TravelClock) Display+=FString::Printf(TEXT("\nJammed    %.1f s"),StaggerEnd-TravelClock);
    }
    else if (Incoming!=INDEX_NONE)
        Display+=FString::Printf(TEXT("\n%s targeting    %.1f s    E to counter or leave the ring"),Creatures[Incoming/2],
            FMath::Max(0.,Warning+LastAlert-TravelClock));
    else
    {
        int32 Best=INDEX_NONE;
        double Range=9400.;
        for (int32 J=0; J<6; ++J)
        {
            const double R=FVector::Dist2D(P,Units[J]);
            if (R<Range && (!Enabled[J] || R<900)) { Best=J; Range=R; }
        }
        if (Best==INDEX_NONE) return;
        FVector Eye;
        FRotator Look;
        PC->GetPlayerViewPoint(Eye,Look);
        const double Deg=FRotator::NormalizeAxis((Units[Best]-P).Rotation().Yaw-Look.Yaw);
        Display+=FString::Printf(TEXT("\n%s   %s %.0f m    %s"),Names[Best],
            FMath::Abs(Deg)<30?TEXT("ahead"):FMath::Abs(Deg)>150?TEXT("behind"):Deg>0?TEXT("on the right"):TEXT("on the left"),Range*.01,
            Best%2?TEXT("Patrol controls"):TEXT("Boss support"));
    }
}
