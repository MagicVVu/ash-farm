#include "CitySiege.h"
#include "AshFarmAudio.h"

#include "Components/BoxComponent.h"
#include "Engine/DamageEvents.h"
#include "MonsterBlood.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "SiegeArt.h"
#include "Sound/SoundWave.h"
#include "TitanAnatomy.h"

namespace TitanArt
{
    constexpr float Windup=2.1f;
    constexpr float VoicePitch(bool bFlying) { return bFlying ? 1.12f : .88f; }
    void Arc(UStaticMeshComponent* Bolt,FVector Origin,FVector Target,double Width)
    {
        const FVector Delta=Target-Origin;
        Bolt->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Delta).ToQuat(),
            (Origin+Target)*.5,FVector(Width,Width,Delta.Size()/1000.)));
    }

    void Voice(AActor* Source,const TCHAR* Cue,float Pitch)
    {
        const auto Path=FString::Printf(TEXT("/Game/0_/Fauna/S_%s.S_%s"),Cue,Cue);
        UGameplayStatics::PlaySoundAtLocation(Source,LoadObject<USoundWave>(nullptr,*Path),Source->GetActorLocation(),.59f,Pitch);
    }
}

ACityTitan::ACityTitan()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Titan")));
    Tags.Add(TEXT("CityTitan"));
}

FName ACityTitan::GetVariant() const { return bFlying ? TEXT("Storm Sail") : TEXT("Railbreaker"); }

FVector ACityTitan::GetAimPoint() const
{
    if (const auto* Body=Rig.Find("Body"))
        return (*Body)->GetComponentTransform().TransformPosition(FVector(0,0,356));
    return GetActorLocation()+FVector(0,0,bFlying ? 0. : 984.);
}

bool ACityTitan::Configure(ACityRelay* Site,bool bAir,FVector Arrival)
{
    bFlying=bAir;
    Target=Site;
    Start=Arrival;
    Anchor=Site->Road+FVector(0,0,bAir ? 1820. : 0.);
    Health=GetMaxHealth();
    auto Bounds=[this](USceneComponent* Parent,FVector Centre,FVector Half)
    {
        auto* Box=NewObject<UBoxComponent>(this);
        Box->SetupAttachment(Parent);
        Box->InitBoxExtent(Half);
        Box->SetRelativeLocation(Centre);
        Box->SetCanEverAffectNavigation(false);
        Box->SetGenerateOverlapEvents(false);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionObjectType(ECC_WorldDynamic);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Box->RegisterComponent();
    };
    // These are weapon queries. Roads must remain passable for an escaping rover.
    using Form=TitanArt::FAnatomy;
    bool bBuilt=true;
    auto Bind=[this,&Bounds,&bBuilt](FName Key,USceneComponent* Parent,FVector Pivot,
        UStaticMesh* Mesh,FVector Centre,FVector Half)
    {
        bBuilt&=Mesh!=nullptr;
        auto* Bone=SiegeArt::Part(this,Parent,Mesh);
        Bone->SetRelativeLocation(Pivot);
        Rig.Add(Key,Bone);
        Bounds(Bone,Centre,Half);
        return Bone;
    };
    auto* Thorax=Bind("Body",GetRootComponent(),FVector::ZeroVector,Form(bAir).Trunk(),{0,0,351},{160,212,172});
    Bounds(Thorax,{0,0,43},{117,143,140});
    Thorax->SetRelativeScale3D(FVector(bAir?.83:1.));
    auto* Skull=Bind("Head",Thorax,{82,0,575},Form(bAir).Skull(),{28,0,23},{129,104,108});
    Bind("Jaw",Skull,{4,0,-67},Form(bAir).Mandible(),{84,0,-21},{73,69,37});
    for (double S : {-1.,1.})
    {
        auto* Arm=Bind(S<0?"ArmL":"ArmR",Thorax,{0,280*S,437},Form(bAir).Arm(S),
            {16,46*S,-101},{94,123,196});
        auto* Hand=Bind(S<0?"FistL":"FistR",Arm,{17,78*S,-302},Form(bAir).Fist(S),
            {19,29*S,-136},{105,101,166});
        Bounds(Hand,{139,0,-337},{96,94,87});
        auto* Leg=Bind(S<0?"HipL":"HipR",Thorax,{0,112*S,0},Form(bAir).Thigh(S),
            {34,18*S,-128},{106,103,153});
        auto* Calf=Bind(S<0?"KneeL":"KneeR",Leg,{68,38*S,-287},Form(bAir).Shin(S),
            {-24,0,-117},{96,78,151});
        Bounds(Calf,{21,0,-292},{142,87,50});
        if (bAir)
        {
            auto* Wing=Bind(S<0?"WingL":"WingR",Thorax,{-117,146*S,423},Form(true).Sail(S,false),
                {-131,345*S,-24},{144,327,152});
            Bind(S<0?"TipL":"TipR",Wing,{-71,650*S,266},Form(true).Sail(S,true),
                {-101,275*S,-161},{132,282,154});
        }
    }
    if (!bBuilt) return false;
    Core=SiegeArt::Part(this,Thorax,SiegeArt::Shape(TEXT("Sphere")),
        TitanArt::Surface(bAir?AshMotorArt::Blue:AshMotorArt::Lamp));
    Core->SetRelativeLocation(FVector(155,0,361));
    Bolt=SiegeArt::Part(this,GetRootComponent(),bAir?Form(true).Lightning():nullptr);
    Bolt->SetAbsolute(true,true,true);
    Bolt->SetCastShadow(false);
    Bolt->SetHiddenInGame(true);
    // A single band uses the surface emitter in cooked games too. No
    // instancing-specific shader variant is required for the warning.
    Rim=SiegeArt::Part(this,GetRootComponent(),Form(bAir).WarningBand());
    Rim->SetAbsolute(true,true,true);
    Rim->SetCastShadow(false);
    Rim->SetHiddenInGame(true);
    Site->Attacker=this;
    SetPhase(EPhase::Arrive,3.8f);
    Pose(0.f);
    return true;
}

void ACityTitan::SetPhase(EPhase Next,float Time)
{
    Timer=Time;
    Phase=Next;
}

void ACityTitan::Pose(float Charge)
{
    const double Sway=FMath::Sin(Age*(bFlying?2.:2.6));
    const double Fall=IsDead()?1.-FMath::Clamp(Timer/2.5,0.,1.):0.;
    const double StrikeTime=Phase==EPhase::Strike ? FMath::Clamp(Timer/.47,0.,1.) : 0.;
    // The fist already reaches the floor slab on the frame that Collapse runs.
    const double Hit=FMath::SmoothStep(.75,1.,double(Charge))+FMath::SmoothStep(0.,.91,StrikeTime);
    const double Raise=FMath::SmoothStep(0.,.71,double(Charge))*(1.-Hit);
    const double March=Phase==EPhase::Arrive ? FMath::Sin(UE_DOUBLE_PI*FMath::Clamp(Timer/3.8,0.,1.)) : 0.;
    const double Stride=FMath::Sin(Age*4.96)*March;
    const double Pulse=Raise+Hit;
    const double SiteHeight=bHunting?0.:(Phase==EPhase::Strike?Locked.Z-Anchor.Z:
        (Target.IsValid()?Target->GetFloors()*320.:0.));
    const double Drop=FMath::Clamp((965.-SiteHeight)/965.,0.,1.);
    const double Pitch=bFlying ? -13.+Sway*4.+12.*Raise-17.*Hit-41.*Fall
        : 1.5*Sway+9.*Raise-(18.+23.*Drop)*Hit-46.*Fall;
    const double HipHeight=bFlying?-297.:628.-129.*Drop*Hit-341.*Fall-29.*Stride*Stride;
    auto* Body=Rig["Body"].Get();
    Body->SetRelativeLocationAndRotation(FVector(bFlying?0.:95.*Hit,23.*Stride,HipHeight),
        FRotator(Pitch,5.*Stride,4.*Stride+Fall*29.));
    Rig["Head"]->SetRelativeRotation(FRotator(-6.-Pitch*.52+13.*Raise-23.*Flash,5.*Sway,0));
    Rig["Jaw"]->SetRelativeRotation(FRotator(-3.-27.*Pulse+3.*Sway-13.*Fall,0,0));
    for (double S : {-1.,1.})
    {
        const double Beat=Stride*S;
        const double Knee=FMath::Max(0.,-S*FMath::Cos(Age*4.96))*March;
        const double Thigh=bFlying?-29.+S*(13.+8.*Sway):20.*Beat+9.*Knee+18.*Drop*Hit+36.*Fall;
        const double Bend=bFlying?-34.-S*10.:-23.*Knee-33.*Drop*Hit-66.*Fall;
        Rig[S<0?"HipL":"HipR"]->SetRelativeRotation(FRotator(Thigh-Pitch,0,0));
        Rig[S<0?"KneeL":"KneeR"]->SetRelativeRotation(FRotator(Bend,0,0));
        const double Swing=bFlying ? -14.+S*8.*Sway+74.*Raise+57.*Hit :
            -14.*Beat-8.+4.*Sway+131.*Raise+(85.-60.*Drop)*Hit;
        const double Fold=bFlying ? 24.+39.*Raise : 15.+21.*Raise-15.*Hit;
        Rig[S<0?"ArmL":"ArmR"]->SetRelativeRotation(FRotator(Swing-Pitch,S*(-19.*Hit+8.*Raise),S*(5.+13.*Raise)));
        Rig[S<0?"FistL":"FistR"]->SetRelativeRotation(FRotator(Fold,0,-S*4.));
        if (bFlying)
        {
            Rig[S<0?"WingL":"WingR"]->SetRelativeRotation(FRotator(0,S*(7.+32.*Fall),
                S*(17.*Sway-16.*Raise+18.*Hit+41.*Fall)));
            Rig[S<0?"TipL":"TipR"]->SetRelativeRotation(FRotator(0,0,S*FMath::Sin(Age*2.-.76)*19.));
        }
    }
    Core->SetRelativeScale3D(FVector(.64,1.03,1.43)*(1.+Pulse*.52+Flash*4.));
}

bool ACityTitan::ApplyCombatHit(float Damage,APawn* Shooter,const FHitResult* Contact)
{
    if (!IsValid(Shooter) || Shooter->GetWorld()!=GetWorld()) return false;
    if (Contact) return TakeDamage(Damage,FPointDamageEvent(Damage,*Contact,-Contact->ImpactNormal,nullptr),
        Shooter->GetController(),Shooter)>0.f;
    return TakeDamage(Damage,FDamageEvent(),Shooter->GetController(),Shooter)>0.f;
}

float ACityTitan::TakeDamage(float DamageAmount,const FDamageEvent& DamageEvent,AController* EventInstigator,AActor* DamageCauser)
{
    if (IsDead() || !CanBeDamaged() || !FMath::IsFinite(DamageAmount) || DamageAmount<=0.f) return 0.f;
    const float Actual=FMath::Min(Health,DamageAmount);
    Health-=Actual;
    const auto* Contact=DamageEvent.IsOfType(FPointDamageEvent::ClassID)
        ? &static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo : nullptr;
    UMonsterBlood::Spray(this,bFlying?EBloodTint::StormSail:EBloodTint::Railbreaker,GetAimPoint(),
        IsValid(DamageCauser) ? DamageCauser->GetActorLocation() : GetActorLocation(),2.7f,Contact);
    Flash=.15f;
    if (IsDead())
    {
        SetActorEnableCollision(false);
        Rim->SetHiddenInGame(true);
        Bolt->SetHiddenInGame(true);
        SetPhase(EPhase::Fall,2.5f);
        Start=GetActorLocation();
        UAshFarmAudio::Death(this,EMonsterVoice::Colossus,TitanArt::VoicePitch(bFlying),GetAimPoint()-GetActorLocation());
        if (auto* Site=Target.Get())
        {
            Site->Cooldown=180.f;
            Site->Pending+=4;
            const int32 Before=Site->Pending;
            Site->RecoverMaterials();
            if (const auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController()); PC && PC->Terminal)
                PC->Terminal->Notify(FString::Printf(TEXT("%s defeated   /   +%d materials   /   %d at relay"),
                    *GetVariant().ToString(),Before-Site->Pending,Site->Pending));
        }
    }
    return Actual;
}

bool ACityTitan::Exposed(APawn* Pawn) const
{
    if (!Pawn) return false;
    FHitResult Hit;
    const FCollisionQueryParams Ray(SCENE_QUERY_STAT(TitanEye),false,this);
    return !GetWorld()->LineTraceSingleByChannel(Hit,GetAimPoint(),Pawn->GetActorLocation(),ECC_Visibility,Ray)
        || Hit.GetActor()==Pawn;
}

void ACityTitan::Warn()
{
    const bool bPlayer=bHunting;
    const double Range=bPlayer ? (bFlying?535.:870.) : 413.;
    const FVector Origin=bPlayer ? Locked : Target->GetActorLocation();
    Rim->SetWorldTransform(FTransform(FQuat::Identity,Origin+FVector(0,0,16),FVector(Range/100.,Range/100.,1.4)));
    Rim->SetHiddenInGame(false);
    if (!bPlayer) TitanArt::Voice(this,bFlying?TEXT("VeilHum"):TEXT("MawWarn"),bFlying?.80f:.67f);
    SetPhase(EPhase::Charge,TitanArt::Windup);
}

void ACityTitan::Strike(AFarmPlayerController* PC)
{
    Rim->SetHiddenInGame(true);
    auto* Site=Target.Get();
    if (!bHunting)
    {
        Locked=Site->GetActorLocation()+FVector(0,0,Site->Floors*320.);
        Site->Collapse();
    }
    else if (PC && PC->GetPawn() && FVector::Dist(PC->GetPawn()->GetActorLocation(),Locked)<(bFlying?535.:870.)
        && Exposed(PC->GetPawn()))
    {
        if (auto* Kit=PC->GetExpeditionLoadout()) Kit->TakeHit(bFlying?31.f:46.f,this);
    }
    if (bFlying)
    {
        TitanArt::Arc(Bolt,Core->GetComponentLocation(),Locked,1.);
        Bolt->SetHiddenInGame(false);
    }
    else if (!bHunting) TitanArt::Voice(this,TEXT("MawRoar"),.72f);
    ++Strikes;
    SetPhase(EPhase::Strike,.47f);
}

void ACityTitan::Step(float Dt,AFarmPlayerController* PC)
{
    auto* Site=Target.Get();
    if (!Site) return;
    Age+=Dt;
    Timer=FMath::Max(0.f,Timer-Dt);
    Flash=FMath::Max(0.f,Flash-Dt);
    const FVector Player=PC->GetPawn()->GetActorLocation();
    if (IsDead())
    {
        const float T=1.f-Timer/2.5f;
        if (bFlying) SetActorLocation(FMath::Lerp(Start,Site->Road+FVector(0,0,111),T*T));
        Pose(0.f);
        return;
    }
    const float Arrival=Phase==EPhase::Arrive ? FMath::SmoothStep(0.f,1.f,1.f-Timer/3.8f) : 1.f;
    const FVector Glide=bFlying ? Site->GetActorRightVector()*(207.*FMath::Sin(Age*.8))+FVector(0,0,79.*FMath::Sin(Age*1.9)) : FVector::ZeroVector;
    const FVector Aim=bHunting ? Locked : Site->GetActorLocation();
    const FVector Location=FMath::Lerp(Start,Anchor,Arrival)+Glide;
    const FVector Look=Phase==EPhase::Arrive && !bFlying && Arrival<.7 ? Anchor : Aim;
    const FRotator Face(0,(Look-Location).Rotation().Yaw,0);
    SetActorLocationAndRotation(Location,FMath::RInterpTo(GetActorRotation(),Face,Dt,3.f));
    Pose(Phase==EPhase::Charge ? 1.f-Timer/TitanArt::Windup : 0.f);
    // Building strikes have their own impact and wind-up cues.
    if (bHunting || Phase==EPhase::Watch || Phase==EPhase::Arrive)
        UAshFarmAudio::Observe(this,EMonsterVoice::Colossus,bHunting,TitanArt::VoicePitch(bFlying),GetAimPoint()-GetActorLocation());
    if (bFlying && Phase==EPhase::Strike)
        TitanArt::Arc(Bolt,Core->GetComponentLocation(),Locked,1.+.22*FMath::Sin(Age*76.));
    if (Timer>0.f) return;
    switch (Phase)
    {
        case EPhase::Arrive: SetPhase(EPhase::Watch,3.5f); break;
        case EPhase::Watch:
        {
            const bool bRuined=Site->Floors==0;
            const bool bInReach=FVector::Dist2D(Player,Location)<(bFlying?4600.:1030.) && FMath::Abs(Player.Z)<560.;
            bHunting=(bRuined || Strikes%2==1) && bInReach && !PC->IsDriving() && !PC->IsJetpackActive() && Exposed(PC->GetPawn());
            if (!bHunting && bRuined) { SetPhase(EPhase::Watch,.65f); break; }
            Locked=bHunting ? (bFlying?Player-FVector(0,0,85):Site->Road) : Site->GetActorLocation();
            Warn();
            break;
        }
        case EPhase::Charge: Strike(PC); break;
        case EPhase::Strike:
            Bolt->SetHiddenInGame(true);
            SetPhase(EPhase::Watch,3.f);
            break;
        default: break;
    }
}
