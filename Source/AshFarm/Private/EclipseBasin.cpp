#include "EclipseBasin.h"
#include "AshFarmAudio.h"
#include "AshFarmFoley.h"
#include "ItemFoley.h"
#include "CalderaLayout.h"
#include "ExpeditionLoadout.h"
#include "AshFarmInventorySubsystem.h"
#include "EclipseWarden.h"
#include "EclipseFlock.h"
#include "FarmPlayerController.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

const FVector AEclipseBasin::Origin(-73000,21000,-10500);

namespace Caldera
{
    const FVector WardenVoiceOffset(0,0,450);
    // UE map coordinates in cm, north along +X, east along +Y. FBXs use the basin's 90 degree yaw.
    using CalderaLayout::Sanctuary;
    const FVector Rooms[] = {Sanctuary+FVector(1870,-1280,5),Sanctuary+FVector(1870,1280,0)};
    const FVector Gate(-340,0,0);
    const FVector Handle(147,0,142);
    const FVector Altar=Sanctuary+FVector(590,-375,4);
    const FVector Logs[] = {{1200,-21900,1686}, {-6600,21400,464}};
    const FVector Nests[] = {{16000,-15300,1180}, {8000,7500,212}, {-9000,-13700,95}};
    const TCHAR* const Branches[] = {TEXT("Quarantine"),TEXT("Observatory"),TEXT("Furnace")};
    const FVector Floor=Sanctuary+FVector(0,0,4);
    const FLinearColor Cold(.06f,.84f,1.f);
    const FLinearColor Hot(1.f,.25f,.055f);
    constexpr float Radius = 260.f;

    FString Bearing(FVector Delta, const AFarmPlayerController* PC)
    {
        FVector Eye;
        FRotator Look;
        PC->GetPlayerViewPoint(Eye,Look);
        const double Angle = FRotator::NormalizeAxis(Delta.Rotation().Yaw - Look.Yaw);
        const TCHAR* Turn = FMath::Abs(Angle)<24 ? TEXT("ahead") : FMath::Abs(Angle)>145 ? TEXT("behind")
            : Angle>0 ? TEXT("on the right") : TEXT("on the left");
        return FString::Printf(TEXT("%s %.0f m"), Turn, Delta.Size2D()*.01);
    }
}

AEclipseBasin::AEclipseBasin()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("District")));
    RootComponent->SetMobility(EComponentMobility::Static);
}

UStaticMeshComponent* AEclipseBasin::Part(const TCHAR* Name, FVector Offset, bool Solid, bool Moving, float Yaw)
{
    const FString Path=FString::Printf(TEXT("/Game/0_/Warehouse/Greyline/Caldera/SM_%s.SM_%s"),Name,Name);
    auto* Mesh=NewObject<UStaticMeshComponent>(this);
    Mesh->SetupAttachment(RootComponent);
    Mesh->SetMobility(Moving ? EComponentMobility::Movable : EComponentMobility::Static);
    Mesh->SetRelativeLocationAndRotation(Offset,FRotator(0,Yaw,0));
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetGenerateOverlapEvents(false);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
    Mesh->SetCollisionProfileName(!Solid ? TEXT("NoCollision") : Moving ? TEXT("BlockAllDynamic") : TEXT("BlockAll"));
    Mesh->SetCastShadow(Solid);
    Mesh->RegisterComponent();
    return Mesh;
}

UPointLightComponent* AEclipseBasin::Lamp(FVector Offset, FLinearColor Tint, float Radius, float Power)
{
    auto* Light=NewObject<UPointLightComponent>(this);
    Light->SetupAttachment(RootComponent);
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetRelativeLocation(Offset);
    Light->SetLightColor(Tint);
    Light->SetAttenuationRadius(Radius);
    if (Radius<850.f)
    {
        Light->SetMaxDrawDistance(8400.f);
        Light->SetMaxDistanceFadeRange(2200.f);
    }
    Light->SetIntensity(Power);
    Light->SetCastShadows(false);
    Light->RegisterComponent();
    return Light;
}

void AEclipseBasin::BeginPlay()
{
    Super::BeginPlay();
    using namespace Caldera;
    Part(TEXT("EclipseHall"),Sanctuary);
    Part(TEXT("CalderaRing"),CalderaLayout::Regent);
    Part(TEXT("AstralRegent"),CalderaLayout::Regent+FVector(0,0,CalderaLayout::PlinthHeight));
    Lamp(CalderaLayout::Regent+FVector(0,0,695),Cold,1470,19000);
    for (const TCHAR* Name : {TEXT("RimWest"),TEXT("RimEast"),TEXT("RimSouth")})
        Part(Name,FVector::ZeroVector);
    Stars=Part(TEXT("SunWheel"),Sanctuary+FVector(0,0,8100),false,true);
    for (int32 I=0; I<2; ++I)
    {
        Part(I==0?TEXT("TideHouse"):TEXT("FluxHouse"),Rooms[I]);
        Door[I]=Part(TEXT("SluiceDoor"),Rooms[I]+Gate,true,true);
        Wheel[I]=Part(TEXT("Valve"),Rooms[I]+Handle,false,true);
        Lights[I]=Lamp(Rooms[I]+FVector(-46,0,225),I?Hot:Cold,470,3400);
        Lamp(Rooms[I]+FVector(-451,0,215),Hot,346,1450);
        Part(TEXT("Votive"),Logs[I],true,false,I==0?0.f:180.f);
        Lamp(Logs[I]+FVector(0,0,147),Cold,360,1800);
    }
    Part(TEXT("Votive"),Altar);
    Lamp(Altar+FVector(0,0,154),Cold,425,2100);
    Heart=Lamp(Sanctuary+FVector(0,0,430),Hot,1280,8500);
    Danger=Part(TEXT("Pulse"),Floor,false,true);
    Ward=Part(TEXT("Ward"),Floor,false,true);
    Danger->SetVisibility(false);
    Ward->SetVisibility(false);
    InstallTide();
    InstallTrials();
    InstallTerritories();
    for (const TCHAR* Name : {TEXT("MasonryNave"),TEXT("MasonryRelays")})
        Part(Name,Sanctuary,false)->SetCastShadow(true);
    for (const TCHAR* Name : {TEXT("MasonryCourts"),
                              TEXT("RimFootings"),TEXT("RimHyphae")})
        Part(Name,FVector::ZeroVector,false)->SetCastShadow(true);
    // Side light is tied to the observation instruments and furnace mouths, not to the camera.
    Lamp(FVector(18420,9540,850+1170),Cold,1820,36500);
    Lamp(FVector(17430,8810,1320),Hot,1020,4300);
    Lamp(FVector(-12870,-14830,470+1960),Hot,1490,31800);
    Lamp(FVector(-11920,-14100,510+1960),Cold,1240,11300);
    Lamp(Sanctuary+FVector(-440,390,584),Cold,1010,15300);
    // Prime the flock before the first crossing of Route 04, and the encounter rigs
    // without spawning the bosses. The streamable handle belongs to this world.
    TArray<FSoftObjectPath> Assets;
    auto Prime=[&](const TCHAR* Family, std::initializer_list<const TCHAR*> Keys)
    {
        for (const TCHAR* Key:Keys)
        {
            const FString Mesh=FString::Printf(TEXT("SM_%s_%s"),Family,Key);
            Assets.Emplace(TEXT("/Game/0_/Warehouse/Greyline/Caldera/")+Mesh+TEXT(".")+Mesh);
        }
    };
    Prime(TEXT("Drifter"),{TEXT("Mantle"),TEXT("Tail"),TEXT("FinL"),TEXT("FinR")});
    Prime(TEXT("Warden"),{TEXT("Body"),TEXT("ClawL"),TEXT("ClawR"),TEXT("Eye"),TEXT("ForeL"),
        TEXT("ForeR"),TEXT("HindL"),TEXT("HindR"),TEXT("Ray")});
    Prime(TEXT("Oracle"),{TEXT("Beam"),TEXT("Bell"),TEXT("Inner"),TEXT("Lens"),TEXT("Lower"),TEXT("Outer"),TEXT("Stream")});
    Prime(TEXT("Foundry"),{TEXT("Body"),TEXT("ForeL"),TEXT("ForeR"),TEXT("GripL"),TEXT("GripR"),TEXT("Heart"),
        TEXT("JawL"),TEXT("JawR"),TEXT("MidL"),TEXT("MidR"),TEXT("Plume"),TEXT("RearL"),TEXT("RearR")});
    GuardianCache=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Assets));
}

void AEclipseBasin::InstallTide()
{
    using namespace Caldera;
    for (const TCHAR* Name : {TEXT("CitadelDome"),TEXT("CitadelSpire"),TEXT("RimGrowth"),
                              TEXT("BlightBridge"),TEXT("BlightGrove")})
        Part(Name,FVector::ZeroVector);
    Part(TEXT("BlightRoots"),FVector::ZeroVector,false);
    const TCHAR* Sectors[]={TEXT("BlightNorth"),TEXT("BlightEast"),TEXT("BlightSouth")};
    const TCHAR* Shared[]={TEXT("RimVeins"),TEXT("CitadelBlight"),TEXT("BlightCore")};
    for (int32 I=0; I<3; ++I)
    {
        Region[I]=Part(Sectors[I],FVector::ZeroVector,false);
        Veins[I]=Part(Shared[I],FVector::ZeroVector,false);
        Husk[I]=Part(TEXT("BlightFrame"),Nests[I]);
        Seed[I]=Part(TEXT("BlightHeart"),Nests[I],false,true);
        NestLights[I]=Lamp(Nests[I]+FVector(0,0,208),FLinearColor(1.f,.032f,.16f),690,6000);
    }
    Flock=GetWorld()->SpawnActor<AEclipseFlock>(Origin,FRotator::ZeroRotator);
}

void AEclipseBasin::UpdateTide(float Dt)
{
    const int32 Pollution=GetPollution();
    if (Pollution!=PreviousPollution)
    {
        PreviousPollution=Pollution;
        // The checkpoint is the last conduit into Brooklyn. Closing it also turns back the flock.
        if (Flock.IsValid()) Flock->SetPollution(Isolated[0]?0:Pollution);
        for (int32 I=0; I<3; ++I)
        {
            Region[I]->SetVisibility(!Isolated[I] && Pollution>0);
            Veins[I]->SetVisibility(Pollution>0);
        }
    }
    for (int32 I=0; I<3; ++I)
    {
        if ((!Isolated[I] && Pollution>0) || Bloom[I]<=0) continue;
        Bloom[I]=FMath::Max(0.f,Bloom[I]-Dt*.72f);
        const float T=Bloom[I];
        Seed[I]->SetRelativeScale3D(FVector(.2+.8*T,.2+.8*T,.05+.95*T));
        NestLights[I]->SetIntensity(6000*T*T);
        if (T<=0) Seed[I]->SetVisibility(false);
    }
}

int32 AEclipseBasin::GetPollution() const
{
    const int32 Base=100-GetRelays()*11-(3-Seals)*26;
    return FMath::RoundToInt(Base*(1.f-.12f*GetIsolatedNests()));
}

AEclipseBasin::ESite AEclipseBasin::Nearest(const AFarmPlayerController* Player) const
{
    using namespace Caldera;
    if (!Player->GetPawn() || Player->IsDriving() || Player->IsJetpackActive() || Fighting()) return ESite::None;
    const FVector P=Player->GetPawn()->GetActorLocation()-Origin;
    // Do not interact through a closed portcullis, a chapel wall or the floor above a device.
    ESite Choice=ESite::None;
    double Best=300.;
    auto Test=[&](ESite Id, FVector At, const UStaticMeshComponent* Accept=nullptr)
    {
        const double D=FVector::Dist2D(P,At);
        if (D>=Best || FMath::Abs(P.Z-At.Z)>140.) return;
        FHitResult Hit;
        FCollisionQueryParams Query(SCENE_QUERY_STAT(CalderaReach),true,Player->GetPawn());
        if (GetWorld()->LineTraceSingleByChannel(Hit,Origin+P+FVector(0,0,48),Origin+At,ECC_Visibility,Query)
            && Hit.GetComponent()!=Accept && Hit.Distance+78.f<D) return;
        Choice=Id;
        Best=D;
    };
    for (int32 I=0; I<2; ++I)
    {
        Test(I?ESite::EastDoor:ESite::WestDoor,Rooms[I]+Gate+FVector(0,0,131),Door[I]);
        Test(I?ESite::Flux:ESite::Water,Rooms[I]+Handle);
        Test(I?ESite::EastLog:ESite::WestLog,Logs[I]+FVector(0,0,115));
    }
    Test(ESite::Altar,Altar+FVector(0,0,120));
    for (int32 I=0; I<3; ++I)
    {
        const FVector At=Nests[I]+FVector(0,0,139);
        const double D=FVector::Dist2D(At,P);
        if (D<415 && FMath::Abs(P.Z-At.Z)<190)
        {
            Best=415;
            Test(I==0?ESite::NorthNest:I==1?ESite::EastNest:ESite::SouthNest,At,Husk[I]);
        }
    }
    return Choice;
}

FString AEclipseBasin::Prompt(ESite Site) const
{
    switch (Site)
    {
        case ESite::WestDoor: return Open[0]?TEXT("Close water gate"):TEXT("Raise water gate");
        case ESite::EastDoor: return Open[1]?TEXT("Close power gate"):TEXT("Raise power gate");
        case ESite::Water: return Powered[0]?TEXT("Review water log"):TEXT("Turn valve to restore cooling");
        case ESite::Flux: return Powered[1]?TEXT("Review power log"):TEXT("Turn valve to power the star wheel");
        case ESite::WestLog: return TEXT("Read Watch Gallery fragment");
        case ESite::EastLog: return TEXT("Read Aqueduct fragment");
        case ESite::NorthNest:
        case ESite::EastNest:
        case ESite::SouthNest:
        {
            const int32 I=static_cast<int32>(Site)-static_cast<int32>(ESite::NorthNest);
            return FString::Printf(TEXT("%s%s spore nest"),Isolated[I] || GetPollution()==0?TEXT("Inspect dormant "):TEXT("Suppress "),Caldera::Branches[I]);
        }
        case ESite::Altar:
            if (Phase==EEclipsePhase::Claimed) return TEXT("Replay containment log");
            if (Phase==EEclipsePhase::Cleansed) return TEXT("Collect 3 clean water");
            return GetRelays()==2 ? TEXT("Wake the Crown Warden") : TEXT("Check sanctuary seal");
        default: return {};
    }
}

void AEclipseBasin::Note(FString Text, float Seconds)
{
    Message=MoveTemp(Text);
    Remaining=Seconds;
    NextReadout=0;
}

void AEclipseBasin::StrikePlayer(float Damage)
{
    const auto* Player=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (auto* Kit=Player ? Player->GetExpeditionLoadout() : nullptr) Kit->TakeHit(Damage,this);
}

bool AEclipseBasin::Interact(AFarmPlayerController* Player)
{
    if (!Player || !Player->GetPawn() || Player->IsDriving() || Player->IsJetpackActive()) return false;
    const FVector P=Player->GetPawn()->GetActorLocation()-Origin;
    if (Fighting())
    {
        if (Phase==EEclipsePhase::Exposed && CalderaLayout::AtCounter(P,GetCounterPoint()-Origin))
            Counter();
        return true;
    }
    if (UseTrial(P)) return true;
    const ESite Site=Nearest(Player);
    if (Site==ESite::None && UseStation(P)) return true;
    switch (Site)
    {
        case ESite::WestDoor:
        case ESite::EastDoor:
        {
            const int32 I=Site==ESite::EastDoor;
            Open[I]=!Open[I];
            Note(Open[I]?TEXT("Gate opening   /   Find the valve inside"):TEXT("Gate closing"),1.3f);
            break;
        }
        case ESite::Water:
        case ESite::Flux:
        {
            const int32 I=Site==ESite::Flux;
            Powered[I]=true;
            Lights[I]->SetLightColor(Caldera::Cold);
            Lights[I]->SetIntensity(7600);
            Note(I?TEXT("02 POWER   /   The star wheel kept turning after the flash.\nWings beat in time with the generator below.")
                  :TEXT("01 WATER   /   They sent the last clean water to the farm.\nThose who stayed behind sealed the return pipe."));
            break;
        }
        case ESite::WestLog:
        case ESite::EastLog:
        {
            const int32 I=Site==ESite::EastLog;
            if (!Read[I]) UAshFarmFoley::Play(this,"PickPaper",.66f);
            Read[I]=true;
            Note(I?TEXT("EAST HALL   /   Mirror Moths hatch by the filters 53 m north.\nThe Warden bears the same eyespots.\nPulse decoded   /   Counter window +2 s")
                  :TEXT("WEST HALL   /   Dawn came twice as the last seed truck crossed.\nOnly Rustwing nests remain on the ridge 62 m south.\nPulse decoded   /   Counter window +2 s"),8);
            break;
        }
        case ESite::NorthNest:
        case ESite::EastNest:
        case ESite::SouthNest:
        {
            const int32 I=static_cast<int32>(Site)-static_cast<int32>(ESite::NorthNest);
            if (Isolated[I] || GetPollution()==0)
                Note(TEXT("The sac has shriveled. No pulse beneath the shell."));
            else
            {
                Isolated[I]=true;
                Note(I==0?TEXT("Route 04 severed   /   Tide Rays are returning"):
                    I==1?TEXT("East grove dormant   /   Veins below the observatory have gone dark"):
                         TEXT("South grove dormant   /   The furnace supply vein is cut"));
            }
            break;
        }
        case ESite::Altar:
            if (Phase==EEclipsePhase::Cleansed) Collect();
            else if (Phase==EEclipsePhase::Claimed) Note(TEXT("Containment log   /   After dark, clean water finally reached the farm."));
            else if (GetRelays()!=2) Note(TEXT("Star wheel offline   /   Restore water and power beyond the north gate"));
            else StartFight();
            break;
        default: return false;
    }
    NextReadout=0;
    return true;
}

bool AEclipseBasin::Fighting() const
{
    return Phase==EEclipsePhase::Tracking || Phase==EEclipsePhase::Charging || Phase==EEclipsePhase::Exposed;
}

void AEclipseBasin::StartFight()
{
    Warden=GetWorld()->SpawnActor<AEclipseWarden>(Origin+Caldera::Floor,FRotator::ZeroRotator);
    if (!Warden.IsValid()) return;
    Phase=EEclipsePhase::Tracking;
    Integrity=Seals=3;
    Clock=3.5f;
    Remaining=0;
    Heart->SetIntensity(19000);
}

void AEclipseBasin::ResetFight(bool Defeat)
{
    Ward->SetVisibility(false);
    Danger->SetVisibility(false);
    if (Warden.IsValid()) Warden->Destroy();
    Warden.Reset();
    Heart->SetIntensity(8500);
    Phase=EEclipsePhase::Dormant;
    Integrity=Seals=3;
    Note(Defeat?TEXT("Shields down   /   Return to the altar to retry"):TEXT("Left sanctuary   /   Utilities online. You can try again."));
}

FVector AEclipseBasin::GetCounterPoint() const
{
    return Origin+Caldera::Sanctuary+FVector(-260,Seals==2?-610:610,12);
}

bool AEclipseBasin::TryWeaponHit(AActor* HitActor, APawn* Shooter)
{
    if (!Shooter || Shooter!=UGameplayStatics::GetPlayerPawn(this,0)) return false;
    const auto* PC=Cast<AFarmPlayerController>(Shooter->GetController());
    const FVector P=Shooter->GetActorLocation()-Origin;
    if (!PC || !PC->Exploring() || PC->IsDriving() || PC->IsJetpackActive()) return false;
    if (TrialShot(HitActor,P)) return true;
    if (SentryShot(HitActor,P)) return true;
    if (Phase!=EEclipsePhase::Exposed || !Warden.IsValid() || HitActor!=Warden.Get()
        || !CalderaLayout::OnNave(P))
        return false;
    Counter();
    return true;
}

void AEclipseBasin::Counter()
{
    Ward->SetVisibility(false);
    --Seals;
    if (Warden.IsValid()) Warden->SetPhase(Seals,false,Origin+Caldera::Sanctuary);
    if (Seals==0)
    {
        if (auto* Boss=Warden.Get())
            UAshFarmAudio::Death(Boss,EMonsterVoice::Colossus,1.f,Caldera::WardenVoiceOffset);
        Warden.Reset(); // The guardian finishes its own departure animation.
        Phase=EEclipsePhase::Cleansed;
        Heart->SetLightColor(Caldera::Cold);
        Heart->SetIntensity(14000);
        Note(TEXT("Source sealed   /   Collect water at the north altar"));
        return;
    }
    Phase=EEclipsePhase::Tracking;
    Clock=2.4f;
    Note(TEXT("Counter landed   /   Warden retargeting"),1.6f);
}

void AEclipseBasin::UpdateFight(const FVector& P, float Dt)
{
    using namespace Caldera;
    UAshFarmAudio::Observe(Warden.Get(),EMonsterVoice::Colossus,true,1.f,WardenVoiceOffset);
    Clock-=Dt;
    if (Clock>0) return;
    if (Phase==EEclipsePhase::Tracking)
    {
        Phase=EEclipsePhase::Charging;
        Clock=1.55f+.25f*Seals;
        Target=FVector(P.X,P.Y,Sanctuary.Z+13);
        Danger->SetRelativeLocation(Target);
        Danger->SetVisibility(true);
        Warden->SetPhase(Seals,true,Origin+Target);
    }
    else if (Phase==EEclipsePhase::Charging)
    {
        Warden->SetPhase(Seals,false,Origin+Caldera::Sanctuary);
        Danger->SetVisibility(false);
        if (FVector::DistSquared2D(P,Target)<=FMath::Square(Radius))
        {
            StrikePlayer(16.f);
            if (--Integrity==0) { ResetFight(true); return; }
            Phase=EEclipsePhase::Tracking;
            Clock=1.9f;
            Note(TEXT("Pulse hit   /   Strafe as soon as the ring appears"),1.6f);
        }
        else
        {
            Phase=EEclipsePhase::Exposed;
            Clock=9.f+2.f*GetRecords()+(Enabled[0]?3.f:0.f);
            Ward->SetRelativeLocation(GetCounterPoint()-Origin);
            Ward->SetVisibility(true);
        }
    }
    else
    {
        Ward->SetVisibility(false);
        Phase=EEclipsePhase::Tracking;
        Clock=2.1f;
        Note(TEXT("Counter missed   /   Wait for the next pulse"),1.6f);
    }
    NextReadout=0;
}

void AEclipseBasin::Collect()
{
    auto* Stock=GetGameInstance()->GetSubsystem<UAshFarmInventorySubsystem>();
    // AddResource accepts partial stacks. Reserve the complete space before issuing one event.
    if (!Stock || Stock->GetFreeCapacity()<3 || !Stock->HasResource("Water"))
    {
        Note(TEXT("Free 3 storage slots   /   Water reserved"));
        return;
    }
    Phase=EEclipsePhase::Claimed;
    if (Stock->AddResource("Water",3)>0) ItemFoley::Pick(this,"Water");
    Note(TEXT("3 clean water stored   /   Source sealed for the season"));
}

void AEclipseBasin::MoveRelays(const FVector& P, float Dt)
{
    using namespace Caldera;
    for (int32 I=0; I<2; ++I)
    {
        const FVector Threshold=Rooms[I]+Gate;
        const FVector D=P-Threshold;
        if (!Open[I] && Lift[I]>0 && FMath::Abs(D.X)<117 && FMath::Abs(D.Y)<178 && D.Z<405)
        {
            Open[I]=true;
            Note(TEXT("Safety lock active   /   Step clear of the doorway"),2);
        }
        const float Goal=Open[I]?1.f:0.f;
        if (Lift[I]!=Goal)
        {
            Lift[I]=FMath::FInterpConstantTo(Lift[I],Goal,Dt,.81f);
            Door[I]->SetRelativeLocation(Threshold+FVector(0,0,302*FMath::SmoothStep(0.f,1.f,Lift[I])));
        }
        if (Powered[I] && Turns[I]<1.f)
        {
            Turns[I]=FMath::Min(1.f,Turns[I]+Dt*.67f);
            Wheel[I]->SetRelativeRotation(FRotator(0,0,Turns[I]*495.f).Quaternion()*FRotator(0,90,0).Quaternion());
        }
    }
}

void AEclipseBasin::UpdateDisplay(AFarmPlayerController* Player, const FVector& P)
{
    using namespace Caldera;
    const bool Causeway=P.X>17000 && P.X<55200 && FMath::Abs(P.Y+16200)<2450;
    if ((!Causeway && P.Size2D()>38600) || P.Z>22300 || !Player->Exploring()) { Display.Reset(); return; }
    if (Incoming==INDEX_NONE && DescribeTrial(Player,P))
    {
        if (Remaining>0) Display+=TEXT("\n")+Message;
        return;
    }
    const TCHAR* District=TEXT("Old Basin");
    if (Causeway) District=TEXT("Route 04    /    South Brooklyn");
    else if (FVector::DistSquared2D(P,CalderaLayout::Regent)<FMath::Square(4400.))
        District=TEXT("Old Basin    /    Astral Regent");
    else if (FVector::DistSquared2D(P,Sanctuary)<FMath::Square(4500.))
        District=TEXT("Old Basin    /    Eclipse Sanctuary");
    Display=FString::Printf(TEXT("%s      Pollution %d%%"),District,GetPollution());
    if (Fighting())
    {
        Display+=FString::Printf(TEXT("\nCrown Warden    Seals %d / 3     Shields %d / 3"),Seals,Integrity);
        if (Phase==EEclipsePhase::Charging)
            Display+=FString::Printf(TEXT("\n%.1f s   %s"),Clock,FVector::Dist2D(P,Target)<=Radius
                ? TEXT("Danger! Leave the orange ring") : TEXT("Clear. Stay outside."));
        else if (Phase==EEclipsePhase::Exposed)
        {
            const FVector D=GetCounterPoint()-Origin-P;
            Display+=FString::Printf(TEXT("\n%.1f s   %s"),Clock,CalderaLayout::AtCounter(P,GetCounterPoint()-Origin)
                ? TEXT("E   Reflect pulse") : *(TEXT("Enter the cyan ring   ")+Bearing(D,Player)));
        }
        else Display+=TEXT("\nTargeting   /   Move when the orange ring appears");
    }
    else
    {
        const ESite Site=Nearest(Player);
        if (FVector::DistSquared2D(P,Sanctuary)>FMath::Square(4500.))
        {
            Display+=TEXT("\nSanctuary   ")+Bearing(Sanctuary-P,Player)+FString::Printf(TEXT("      Fragments %d / 2"),GetRecords());
            const FVector D=Logs[P.Y>0?1:0]-P;
            if (D.Size2D()<9500) Display+=TEXT("\nFragment   ")+Bearing(D,Player);
            if (GetPollution()==0) Display+=TEXT("\nSource sealed   /   Spread to the city stopped");
            else
            {
                int32 NearestNest=INDEX_NONE;
                for (int32 I=0; I<3; ++I)
                    if (!Isolated[I] && (NearestNest==INDEX_NONE ||
                        FVector::DistSquared2D(P,Nests[I])<FVector::DistSquared2D(P,Nests[NearestNest]))) NearestNest=I;
                Display+=FString::Printf(TEXT("\nNests suppressed %d / 3    %s"),GetIsolatedNests(),
                    Isolated[0]?TEXT("City protected"):TEXT("Spreading north along Route 04"));
                if (NearestNest!=INDEX_NONE)
                    Display+=FString::Printf(TEXT("\n%s nest    %s"),Branches[NearestNest],*Bearing(Nests[NearestNest]-P,Player));
            }
        }
        else if (Phase==EEclipsePhase::Claimed)
            Display+=FString::Printf(TEXT("\nCleared this season    /    Fragments %d / 2"),GetRecords());
        else if (GetRelays()<2)
        {
            const int32 I=Powered[0] || (!Powered[1] && P.Y>Sanctuary.Y) ? 1 : 0;
            const bool Inside=FMath::Abs(P.Y-Rooms[I].Y)<370 && P.X>Sanctuary.X+1530 && P.X<Sanctuary.X+2190;
            Display+=FString::Printf(TEXT("\nUtilities %d / 2    %s %s    %s"),GetRelays(),I?TEXT("02 Power"):TEXT("01 Water"),
                Inside?TEXT("valve"):TEXT("gate"),*Bearing(Rooms[I]+(Inside?Handle:Gate)-P,Player));
        }
        else Display+=TEXT("\nNorth altar   ")+Bearing(Altar-P,Player);
        if (Site!=ESite::None) Display+=TEXT("\nE    ")+Prompt(Site);
        else if (Player->IsJetpackActive() || Player->IsDriving()) Display+=TEXT("\nApproach the controls on foot");
        else TerritoryHint(Player,P);
    }
    if (Remaining>0) Display+=TEXT("\n")+Message;
}

void AEclipseBasin::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !PC->GetPawn()) return;
    const FVector P=PC->GetPawn()->GetActorLocation()-Origin;
    // Farm calendar speed must not shorten the dodge or interaction window.
    const float Dt=DeltaSeconds/FMath::Max(.001f,UGameplayStatics::GetGlobalTimeDilation(this));
    Remaining-=Dt;
    if (Fighting())
    {
        if (!Warden.IsValid() || !PC->Exploring() || PC->IsJetpackActive() || PC->IsDriving() || PC->IsIncapacitated()
            || !CalderaLayout::OnNave(P))
            ResetFight(false);
        else UpdateFight(P,Dt);
    }
    UpdateTrials(PC,P,Dt);
    AdvancePatrols(PC,P,Dt);
    MoveRelays(P,Dt);
    UpdateTide(Dt);
    if (P.SizeSquared2D()<FMath::Square(48000.) && GetRelays()>0)
    {
        Spin=FMath::Fmod(Spin+Dt*(Fighting()?19.f:3.f*GetRelays()),360.f);
        Stars->SetRelativeRotation(FRotator(0,0,Spin).Quaternion()*FRotator(0,90,0).Quaternion());
    }
    NextReadout-=Dt;
    if (NextReadout<=0)
    {
        UpdateDisplay(PC,P);
        NextReadout=Fighting() || Courts[0].Active() || Courts[1].Active() ? .05f : .14f;
    }
}
