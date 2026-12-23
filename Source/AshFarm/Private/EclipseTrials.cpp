#include "EclipseBasin.h"
#include "AshFarmAudio.h"
#include "ItemFoley.h"
#include "CalderaLayout.h"
#include "EclipseOracle.h"
#include "EclipseFoundry.h"
#include "AshFarmInventorySubsystem.h"
#include "FarmPlayerController.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace EclipseCourts
{
    // Same local cm as Tools/Caldera/courts.py, converted to UE north/east/up.
    const FVector Center[]={{17800,9100,1170},{-12500,-14500,1960}};
    const FVector Console[]={Center[0]+FVector(-935,392,0),Center[1]+FVector(770,-394,0)};
    const FVector Sockets[]={{-384,-665,9},{-384,665,9},{768,0,9}};
    const TCHAR* const Sites[]={TEXT("Observatory"),TEXT("Spiral Furnace")};
    const TCHAR* const Guardians[]={TEXT("Star Ray Matriarch"),TEXT("Molten Forge King")};
    constexpr float GuardianPitch[]={1.24f,.81f};
    const FVector GuardianVoiceOffset[]={{0,0,845},{0,0,245}};
    const TCHAR* const Spoils[]={TEXT("2 clean water"),TEXT("3 materials")};
    constexpr float LensRadius=204.f;
    float FrontSpeed(int32 Health, bool bQuenched)
    {
        return (605.f-35.f*Health)*(bQuenched?.75f:1.f);
    }

    bool OnFloor(int32 I, const FVector& P)
    {
        const FVector Delta=P-Center[I];
        return Delta.Size2D() <= (I?1170.:1400.) && Delta.Z>=0 && Delta.Z<350;
    }

    bool NearConsole(int32 I, const FVector& P)
    {
        return OnFloor(I,P) && FVector::Dist2D(P,Console[I])<275 && P.Z-Console[I].Z<155;
    }

    void Animate(AActor* Boss, int32 Health, bool bWindUp, const FVector& At)
    {
        if (auto* Ray=Cast<AEclipseOracle>(Boss)) Ray->SetPhase(Health,bWindUp,At);
        if (auto* Crab=Cast<AEclipseFoundry>(Boss)) Crab->SetPhase(Health,bWindUp,At);
    }
}

EEclipsePhase AEclipseBasin::GetTrialPhase(int32 Index) const
{
    return Index>=0 && Index<2 ? Courts[Index].Stage : EEclipsePhase::Dormant;
}

int32 AEclipseBasin::GetTrialSeals(int32 Index) const
{
    return Index>=0 && Index<2 ? Courts[Index].Health : 0;
}

int32 AEclipseBasin::GetTrialIntegrity(int32 Index) const
{
    return Index>=0 && Index<2 ? Courts[Index].Shield : 0;
}

FVector AEclipseBasin::GetTrialTarget(int32 Index) const
{
    using namespace EclipseCourts;
    if (Index==0) return Origin+Center[0]+Sockets[FMath::Clamp(3-Courts[0].Health,0,2)];
    return Index==1 ? Origin+Center[1] : FVector::ZeroVector;
}

float AEclipseBasin::GetWaveRadius() const
{
    return Courts[1].Wave;
}

void AEclipseBasin::InstallTrials()
{
    using namespace EclipseCourts;
    for (int32 I=0; I<2; ++I)
    {
        auto& Trial=Courts[I];
        Part(I?TEXT("CourtForge"):TEXT("CourtLens"),FVector::ZeroVector);
        Part(TEXT("Votive"),Console[I],true,false,I?0.f:180.f);
        Trial.Beacon=Lamp(Console[I]+FVector(0,0,174),I?FLinearColor(1,.22f,.04f):FLinearColor(.07f,.8f,1),580,4200);
        Trial.Marker=Part(I?TEXT("Pulse"):TEXT("Ward"),Center[I]+FVector(0,0,10),false,true);
        Trial.Marker->SetVisibility(false);
    }
}

bool AEclipseBasin::CanUsePointer(const AFarmPlayerController* Player, bool Secondary) const
{
    using namespace EclipseCourts;
    if (!Player || !Player->GetPawn()) return false;
    const FVector P=Player->GetPawn()->GetActorLocation()-Origin;
    // Keep the trigger free for ranged hits during trials. E can still use a live counter.
    if (Fighting()) return Secondary && Phase==EEclipsePhase::Exposed &&
        CalderaLayout::AtCounter(P,GetCounterPoint()-Origin);
    if (Courts[0].Active() || Courts[1].Active())
        return Secondary && Courts[1].Stage==EEclipsePhase::Exposed && OnFloor(1,P);
    if (Secondary && Incoming!=INDEX_NONE) return true;
    if (NearConsole(0,P) || NearConsole(1,P)) return true;
    return Nearest(Player)!=ESite::None || NearbyStation(P)!=INDEX_NONE;
}

bool AEclipseBasin::UseTrial(const FVector& P)
{
    using namespace EclipseCourts;
    for (int32 I=0; I<2; ++I)
    {
        auto& Trial=Courts[I];
        if (Trial.Active())
        {
            if (I && Trial.Stage==EEclipsePhase::Exposed && Trial.Boss.IsValid() && OnFloor(I,P))
                ResolveTrial(I,true);
            return true;
        }
        if (!NearConsole(I,P)) continue;
        if (Trial.Stage==EEclipsePhase::Claimed)
            Note(I?TEXT("The forge falls silent. A seed convoy badge glints in the ash."):TEXT("Observation log   /   The sky south of the city went dark first."));
        else if (Trial.Stage==EEclipsePhase::Cleansed)
        {
            auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
            const int32 Count=I?3:2;
            const FName Resource(I?TEXT("Materials"):TEXT("Water"));
            if (Stock && Stock->GetRoomFor(Resource)>=Count)
            {
                Trial.Stage=EEclipsePhase::Claimed;
                if (Stock->AddResource(Resource,Count)>0) ItemFoley::Pick(this,Resource);
                Note(FString::Printf(TEXT("%s stored   /   Claimed this season"),Spoils[I]));
            }
            else Note(I ? FString(TEXT("Materials limit   /   Reward reserved")) : FString::Printf(TEXT("Free %d storage slots   /   Reward reserved"),Count));
        }
        else
        {
            if (I) Trial.Boss=GetWorld()->SpawnActor<AEclipseFoundry>(Origin+Center[I],FRotator::ZeroRotator);
            else Trial.Boss=GetWorld()->SpawnActor<AEclipseOracle>(Origin+Center[I],FRotator(0,180,0));
            if (!Trial.Boss.IsValid()) return false;
            Trial.Stage=EEclipsePhase::Tracking;
            Trial.Timer=2.6f;
            Trial.Health=Trial.Shield=3;
            Remaining=0;
        }
        NextReadout=0;
        return true;
    }
    return false;
}

bool AEclipseBasin::TrialShot(AActor* HitActor, const FVector& P)
{
    using namespace EclipseCourts;
    for (int32 I=0; I<2; ++I)
    {
        const auto& Trial=Courts[I];
        if (!Trial.Boss.IsValid() || HitActor!=Trial.Boss.Get() || !OnFloor(I,P)) continue;
        if (I ? Trial.Stage!=EEclipsePhase::Exposed :
            (Trial.Stage!=EEclipsePhase::Charging || FVector::Dist2D(Origin+P,GetTrialTarget(I))>LensRadius)) return false;
        ResolveTrial(I,true);
        return true;
    }
    return false;
}

void AEclipseBasin::ResolveTrial(int32 I, bool Success)
{
    using namespace EclipseCourts;
    auto& Trial=Courts[I];
    Trial.Marker->SetVisibility(false);
    Trial.Wave=0;
    Trial.Timer=1.8f;
    Trial.Stage=EEclipsePhase::Tracking;
    if (Success) --Trial.Health;
    else
    {
        --Trial.Shield;
        StrikePlayer(16.f);
    }
    Animate(Trial.Boss.Get(),Trial.Health,false,Origin+Center[I]);
    if (!Trial.Health)
    {
        Trial.Stage=EEclipsePhase::Cleansed;
        if (auto* Boss=Trial.Boss.Get())
            UAshFarmAudio::Death(Boss,EMonsterVoice::Colossus,GuardianPitch[I],GuardianVoiceOffset[I]);
        Trial.Boss.Reset();
        Trial.Beacon->SetLightColor(FLinearColor(.12f,1,.45f));
        Isolated[I+1]=true;
        Note(FString::Printf(TEXT("%s defeated   /   Claim your reward at the green altar"),Guardians[I]));
    }
    else Note(Success?TEXT("Seal broken"):I?TEXT("Wave hit   /   Jump as the orange ring approaches"):TEXT("Beam burn   /   Stay on the cyan pad"),1.55f);
    NextReadout=0;
}

void AEclipseBasin::UpdateTrials(AFarmPlayerController* PC, const FVector& P, float Dt)
{
    using namespace EclipseCourts;
    for (int32 I=0; I<2; ++I)
    {
        auto& Trial=Courts[I];
        if (!Trial.Active()) continue;
        if (!Trial.Shield || !Trial.Boss.IsValid() || !OnFloor(I,P) || !PC->Exploring()
            || PC->IsJetpackActive() || PC->IsDriving() || PC->IsIncapacitated())
        {
            Note(Trial.Shield?TEXT("Left arena   /   Retry from the altar"):TEXT("Shields down   /   Return to the altar"),3);
            if (Trial.Boss.IsValid()) Trial.Boss->Destroy();
            Trial.Boss.Reset();
            Trial.Stage=EEclipsePhase::Dormant;
            Trial.Health=Trial.Shield=3;
            Trial.Wave=0;
            Trial.Marker->SetVisibility(false);
            continue;
        }
        UAshFarmAudio::Observe(Trial.Boss.Get(),EMonsterVoice::Colossus,true,GuardianPitch[I],GuardianVoiceOffset[I]);
        Trial.Timer-=Dt;
        if (Trial.Timer>0) continue;
        if (Trial.Stage==EEclipsePhase::Tracking)
        {
            Trial.Stage=EEclipsePhase::Charging;
            Trial.Timer=I?1.8f:4.5f+.35f*Trial.Health+(Enabled[2]?2.f:0.f);
            Animate(Trial.Boss.Get(),Trial.Health,true,I?Origin+P:GetTrialTarget(I));
            if (!I)
            {
                Trial.Marker->SetRelativeLocation(GetTrialTarget(0)-Origin);
                Trial.Marker->SetRelativeScale3D(FVector(LensRadius/125.,LensRadius/125.,1));
                Trial.Marker->SetVisibility(true);
            }
        }
        else if (!I)
        {
            ResolveTrial(0,FVector::Dist2D(Origin+P,GetTrialTarget(0))<=LensRadius);
        }
        else if (Trial.Stage==EEclipsePhase::Exposed)
        {
            Trial.Stage=EEclipsePhase::Tracking;
            Trial.Timer=1.8f;
            Note(TEXT("Core closed   /   Wait for the next slam"),1.4f);
        }
        else
        {
            // Sweep the wavefront once per strike, even if a slow frame skipped over the player.
            if (Trial.Wave==0)
            {
                Animate(Trial.Boss.Get(),Trial.Health,false,Origin+P);
                Trial.Marker->SetVisibility(true);
            }
            Trial.Wave=225.f-Trial.Timer*FrontSpeed(Trial.Health,Enabled[4]);
            Trial.Marker->SetRelativeScale3D(FVector(Trial.Wave/260.,Trial.Wave/260.,1));
            if (Trial.Wave<FVector::Dist2D(P,Center[1])) continue;
            if (P.Z-Center[1].Z<133.) ResolveTrial(1,false);
            else
            {
                Trial.Wave=0;
                Trial.Marker->SetVisibility(false);
                Trial.Stage=EEclipsePhase::Exposed;
                Trial.Timer=6;
            }
        }
    }
}

bool AEclipseBasin::DescribeTrial(AFarmPlayerController* PC, const FVector& P)
{
    using namespace EclipseCourts;
    for (int32 I=0; I<2; ++I)
    {
        const auto& Trial=Courts[I];
        if (FVector::Dist2D(P,Center[I])>2350 || FMath::Abs(P.Z-Center[I].Z)>2300) continue;
        Display=FString::Printf(TEXT("Old Basin    /    %s      Pollution %d%%\n%s"),Sites[I],GetPollution(),Guardians[I]);
        if (Trial.Active())
        {
            Display+=FString::Printf(TEXT("    Seals %d / 3     Shields %d / 3\n"),Trial.Health,Trial.Shield);
            if (Trial.Stage==EEclipsePhase::Tracking)
                Display+=I?TEXT("Keep back   /   Space to jump over the orange wave"):TEXT("Wait for a cyan pad, then step onto it to reflect starlight");
            else if (!I)
            {
                const double D=FVector::Dist2D(Origin+P,GetTrialTarget(0));
                const TCHAR* const Compass[]={TEXT("SW"),TEXT("SE"),TEXT("north")};
                Display+=FString::Printf(TEXT("%.1f s   "),Trial.Timer);
                Display+=D<=LensRadius?TEXT("Stay on the cyan pad to reflect"):
                    FString::Printf(TEXT("Reach the %s pad    %.1f m"),Compass[3-Trial.Health],D*.01);
            }
            else if (Trial.Stage==EEclipsePhase::Exposed)
                Display+=FString::Printf(TEXT("%.1f s    E    Strike the core"),Trial.Timer);
            else if (Trial.Wave==0)
                Display+=FString::Printf(TEXT("Slam in %.1f s    /    Back away"),Trial.Timer);
            else
                Display+=(FVector::Dist2D(P,Center[I])-Trial.Wave)/FrontSpeed(Trial.Health,Enabled[4])<.43
                    ?TEXT("Space    Jump now!"):TEXT("Heat wave incoming   /   Get ready to jump");
        }
        else if (PC->IsDriving() || PC->IsJetpackActive()) Display+=TEXT("\nApproach the altar on foot");
        else if (!NearConsole(I,P))
            Display+=FString::Printf(TEXT("\nTake the ramp to the altar %s    %.0f m"),I?TEXT("N"):TEXT("S"),FVector::Dist2D(P,Console[I])*.01);
        else if (Trial.Stage==EEclipsePhase::Cleansed)
            Display+=FString::Printf(TEXT("\nE    Claim %s"),Spoils[I]);
        else Display+=Trial.Stage==EEclipsePhase::Claimed?TEXT("    Defeated\nE    Inspect ruins"):TEXT("\nE    Wake boss   /   Leave the arena to retry");
        return true;
    }
    return false;
}
