#include "TowerSerpent.h"
#include "AshFarmAudio.h"

#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DamageEvents.h"
#include "MonsterBlood.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "GreylineRover.h"
#include "Kismet/GameplayStatics.h"
#include "TowerSerpentArt.h"

namespace SpireViper
{
    // ny_plan (4,12). City meshes are imported with the north axis along UE X.
    const FVector Tower(88000.,-40800.,0.);
    const FVector Rest(-2450.,-1550.,3250.);
    const FVector Mouth(1110.,0.,-130.);
    constexpr float Charge=1.55f;
    constexpr float VoicePitch=1.32f;
    constexpr float Residue=1.6f;
    constexpr double Radius=285.;
    constexpr double Range=7000.;

    FVector TargetOf(const AFarmPlayerController& PC)
    {
        return PC.IsDriving() ? PC.GetRover()->GetActorLocation()+FVector(0,0,125) : PC.GetPawn()->GetActorLocation();
    }

    void WeaponTarget(UShapeComponent* Shape,USceneComponent* Parent)
    {
        Shape->SetupAttachment(Parent);
        Shape->SetCanEverAffectNavigation(false);
        Shape->SetGenerateOverlapEvents(false);
        Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shape->SetCollisionObjectType(ECC_WorldDynamic);
        Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shape->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Shape->RegisterComponent();
    }
}

ATowerSerpent::ATowerSerpent()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SpireViper")));
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.5f;
}

ATowerSerpent* ATowerSerpent::Install(UWorld* World)
{
    if (!World || !World->IsGameWorld()) return nullptr;
    auto* Viper=World->SpawnActor<ATowerSerpent>(SpireViper::Tower,FRotator::ZeroRotator);
    if (!Viper) return nullptr;
    SerpentArt::Build(Viper,Viper->Head,Viper->Jaw,Viper->Hood,Viper->Neck,Viper->Spit,Viper->Warning,Viper->Impact,Viper->Mist);
    if (!Viper->Head || !Viper->Jaw || !Viper->Hood || !Viper->Spit || !Viper->Warning || !Viper->Impact || !Viper->Mist)
    {
        Viper->Destroy();
        return nullptr;
    }
    Viper->Health=Viper->GetMaxHealth();
    Viper->Sleep();
    Viper->BindTargets();
    return Viper;
}

void ATowerSerpent::BindTargets()
{
    auto* Skull=NewObject<UBoxComponent>(this);
    Skull->InitBoxExtent(FVector(532.,385.,303.));
    Skull->SetRelativeLocation(FVector(488.,0.,-49.));
    SpireViper::WeaponTarget(Skull,Head);
    for (const auto& Segment : Neck)
    {
        auto* Throat=NewObject<USphereComponent>(this);
        Throat->InitSphereRadius(212.f);
        Throat->SetUsingAbsoluteScale(true);
        SpireViper::WeaponTarget(Throat,Segment);
    }
    // Match the artist's path, with denser samples towards the narrowing tail.
    constexpr int32 Samples=320;
    FVector Last=SerpentArt::Path(0.);
    for (int32 I=1; I<=Samples; ++I)
    {
        const double T=double(I)/Samples;
        const FVector Next=SerpentArt::Path(T);
        const double Width=SerpentArt::Radius(T)*.9;
        const double Span=FVector::Distance(Last,Next);
        if (Width<42.) break;
        if (Span<Width*1.7 && I<Samples) continue;
        auto* Coil=NewObject<UBoxComponent>(this);
        Coil->InitBoxExtent(FVector(Span*.51,Width,Width));
        Coil->SetRelativeLocationAndRotation((Last+Next)*.5,(Next-Last).Rotation());
        SpireViper::WeaponTarget(Coil,GetRootComponent());
        Last=Next;
    }
}

FName ATowerSerpent::GetAction() const
{
    static const FName Names[]={"Dormant","Watch","Windup","Spit","Recover","Repelled"};
    return Names[static_cast<uint8>(Phase)];
}

FVector ATowerSerpent::GetAimPoint() const
{
    return Head ? Head->GetComponentTransform().TransformPosition(FVector(488,0,-49)) : GetActorLocation()+SpireViper::Rest;
}

FString ATowerSerpent::GetWarning() const
{
    if (Phase==EPhase::Windup) return TEXT("SPIRE VIPER    Venom incoming    Leave the ring");
    if (Phase==EPhase::Spit) return TEXT("SPIRE VIPER    Take cover");
    if (IsPoisoned()) return TEXT("SPIRE VIPER    Poisoned");
    if (Phase==EPhase::Recover && Time<SpireViper::Residue) return TEXT("SPIRE VIPER    Avoid the venom");
    return {};
}

void ATowerSerpent::Sleep()
{
    Phase=EPhase::Dormant;
    Warning->SetHiddenInGame(true);
    Spit->SetHiddenInGame(true);
    Impact->SetHiddenInGame(true);
    Mist->SetHiddenInGame(true);
    Head->SetRelativeLocationAndRotation(SpireViper::Rest,FRotator(-22.,-158.,0.));
    Jaw->SetRelativeRotation(FRotator::ZeroRotator);
    Hood->SetRelativeScale3D(FVector(1.,.67,1.));
    SerpentArt::PoseNeck(Neck,Head);
    SetActorTickInterval(.5f);
}

void ATowerSerpent::Pose(float Dt,FVector Target)
{
    const double Raise=Phase==EPhase::Windup ? FMath::SmoothStep(0.f,1.f,Time/SpireViper::Charge) : 0.;
    const double Fire=Phase==EPhase::Spit ? 1.-FMath::SmoothStep(.08,.5,double(Time)) : 0.;
    const double Fall=IsRepelled() ? FMath::SmoothStep(0.,2.,double(Time)) : 0.;
    const double Lift=Raise+Fire;
    const double Sway=FMath::Sin(Age*1.7);
    const FVector Base=SpireViper::Rest+FVector(164.*Raise-194.*Fire+407.*Fall+Recoil*125.,
        87.*Sway,63.*FMath::Sin(Age*2.1)+218.*Raise-690.*Fall);
    FRotator Facing=(Target-GetActorLocation()-Base).Rotation();
    Facing.Yaw=-158.+FMath::Clamp(FRotator::NormalizeAxis(Facing.Yaw+158.),-91.,91.);
    Facing.Pitch=FMath::Clamp(Facing.Pitch,-77.,70.)+5.*Raise+11.*Recoil;
    Facing.Roll=5.*Sway;
    if (IsRepelled()) Facing=FRotator(-66,-143,29);
    Head->SetRelativeLocationAndRotation(Base,FMath::RInterpTo(Head->GetRelativeRotation(),Facing,Dt,5.f));
    Jaw->SetRelativeRotation(FRotator(-3.-37.*Lift-8.*Recoil-8.*Fall,0.,0.));
    Hood->SetRelativeScale3D(FVector(1.,.67+(.1+.23*Lift)*(1.-Fall),1.));
    SerpentArt::PoseNeck(Neck,Head);
}

bool ATowerSerpent::CanStrike(const AFarmPlayerController& Player,FVector Target) const
{
    const FVector Origin=Head->GetComponentLocation();
    const FVector ToTarget=Target-Origin;
    if (ToTarget.SizeSquared()>FMath::Square(SpireViper::Range) || ToTarget.SizeSquared()<FMath::Square(1300.)) return false;
    if (FVector::DotProduct(Head->GetForwardVector(),ToTarget.GetSafeNormal())<.96) return false;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpireSight),false,this);
    Query.AddIgnoredActor(Player.GetPawn());
    if (Player.IsDriving()) Query.AddIgnoredActor(Player.GetRover());
    return !GetWorld()->LineTraceTestByChannel(Origin,Target,ECC_Visibility,Query);
}

void ATowerSerpent::WindUp(const AFarmPlayerController& Player,FVector Target)
{
    // The ring and projectile use the same fixed point, even after the player dodges.
    Locked=Target;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(SpireMark),false,this);
    Query.AddIgnoredActor(Player.GetPawn());
    if (Player.IsDriving()) Query.AddIgnoredActor(Player.GetRover());
    FHitResult Floor;
    if (GetWorld()->LineTraceSingleByChannel(Floor,Target,Target-FVector(0,0,260),ECC_Visibility,Query))
        Locked=Floor.ImpactPoint+FVector(0,0,11);
    Warning->SetWorldLocation(Locked);
    Warning->SetWorldScale3D(FVector(SpireViper::Radius*.01,SpireViper::Radius*.01,1.));
    Warning->SetHiddenInGame(false);
    Phase=EPhase::Windup;
    Time=0.f;
}

void ATowerSerpent::Fly()
{
    const double T=FMath::Clamp(double(Time/Flight),0.,1.);
    const FVector From=Spit->GetComponentLocation();
    const FVector To=FMath::Lerp(Launch,Locked,T)+FVector(0,0,4.*T*(1.-T)*Flight*275.);
    Spit->SetWorldLocationAndRotation(To,(To-From).Rotation());
    // Sweep the full step to catch walls, elevated trains and roofs at low frame rates.
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(SpireVenom),false,this);
    const bool Blocked=GetWorld()->SweepSingleByChannel(Hit,From,To,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(52.f),Query);
    if (!Blocked && T<1.) return;
    Splash=Blocked ? Hit.Location : To;
    // Only solid surfaces support a puddle. Shots at airborne targets disperse in space.
    if (Blocked && !Cast<APawn>(Hit.GetActor()) && !Cast<AGreylineRover>(Hit.GetActor()))
    {
        const FVector Normal=Hit.ImpactNormal;
        Impact->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Normal).ToQuat(),Hit.ImpactPoint+Normal*7.,
            FVector(SpireViper::Radius*.01,SpireViper::Radius*.01,1.)));
        Impact->SetHiddenInGame(false);
    }
    else
    {
        Mist->SetWorldLocation(Splash);
        Mist->SetWorldScale3D(FVector(.25));
        Mist->SetHiddenInGame(false);
    }
    Spit->SetHiddenInGame(true);
    Warning->SetHiddenInGame(true);
    Phase=EPhase::Recover;
    Time=0.f;
    bExposed=false;
}

void ATowerSerpent::Venom(float Dt,AFarmPlayerController& Player)
{
    auto* Kit=Player.GetExpeditionLoadout();
    if (!Kit || Kit->IsDowned()) { PoisonTicks=0; return; }
    if (IsPoisoned())
    {
        PoisonDelay-=Dt;
        if (PoisonDelay<=0.f)
        {
            --PoisonTicks;
            PoisonDelay+=1.1f;
            Kit->TakeHit(6.f,this);
        }
    }
    if (Phase!=EPhase::Recover || Time>=SpireViper::Residue || bExposed) return;
    const FVector Visitor=Player.GetPawn()->GetActorLocation();
    if (FVector::DistSquared(Splash,Visitor)>FMath::Square(SpireViper::Radius)) return;
    FCollisionQueryParams Ray(SCENE_QUERY_STAT(SpireCover),false,this);
    Ray.AddIgnoredActor(Player.GetPawn());
    if (GetWorld()->LineTraceTestByChannel(Splash,Visitor,ECC_Visibility,Ray)) return;
    if (Kit->TakeHit(26.f,this))
    {
        bExposed=true;
        PoisonTicks=3;
        PoisonDelay=1.1f;
    }
}

void ATowerSerpent::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !PC->GetPawn()) return;
    const float Dt=FMath::Min(.15f,DeltaSeconds/FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this)));
    if (IsRepelled())
    {
        Time+=Dt;
        Pose(Dt,FVector::ZeroVector);
        if (Time>=2.f) SetActorTickEnabled(false);
        return;
    }
    const FVector Visitor=SpireViper::TargetOf(*PC);
    if (!PC->Exploring() || PC->IsIncapacitated() ||
        FVector::DistSquared(Visitor,GetActorLocation()+SpireViper::Rest)>FMath::Square(14000.))
    {
        if (Phase!=EPhase::Dormant) Sleep();
        PoisonTicks=0;
        return;
    }
    if (PC->Terminal && PC->Terminal->Modal()) return;
    if (Phase==EPhase::Dormant)
    {
        SetActorTickInterval(0.f);
        Phase=EPhase::Watch;
        Time=0.f;
    }
    Time+=Dt;
    Age+=Dt;
    Recoil=FMath::Max(0.f,Recoil-Dt*4.f);
    Pose(Dt,Phase==EPhase::Windup || Phase==EPhase::Spit ? Locked : Visitor);
    if (Phase==EPhase::Watch)
    {
        if (Time>.6f && CanStrike(*PC,Visitor)) WindUp(*PC,Visitor);
    }
    else if (Phase==EPhase::Windup)
    {
        Warning->SetWorldScale3D(FVector(SpireViper::Radius*.01,SpireViper::Radius*.01,1.4+.4*FMath::Sin(Time*17.)));
        if (Time>=SpireViper::Charge)
        {
            Launch=Head->GetComponentTransform().TransformPosition(SpireViper::Mouth);
            Flight=FMath::Clamp(float(FVector::Distance(Launch,Locked)/4950.),.56f,1.35f);
            Spit->SetWorldLocationAndRotation(Launch,(Locked-Launch).Rotation());
            Spit->SetHiddenInGame(false);
            Phase=EPhase::Spit;
            Time=0.f;
        }
    }
    else if (Phase==EPhase::Spit) Fly();
    else if (Phase==EPhase::Recover)
    {
        if (!Mist->bHiddenInGame)
        {
            const double T=Time/SpireViper::Residue;
            Mist->SetWorldLocation(Splash-FVector(0,0,128.*T*T));
            Mist->SetWorldScale3D(FVector(SpireViper::Radius*.01*FMath::SmoothStep(0.,.23,T)));
            if (T>=1.) Mist->SetHiddenInGame(true);
        }
        if (Time>=SpireViper::Residue && !Impact->bHiddenInGame) Impact->SetHiddenInGame(true);
        if (Time>3.5f) { Phase=EPhase::Watch; Time=0.f; }
    }
    const bool bEngaged=Phase==EPhase::Windup || Phase==EPhase::Spit || Phase==EPhase::Recover;
    UAshFarmAudio::Observe(this,EMonsterVoice::Colossus,bEngaged,SpireViper::VoicePitch,GetAimPoint()-GetActorLocation());
    Venom(Dt,*PC);
}

bool ATowerSerpent::ApplyCombatHit(float Damage,APawn* Shooter,const FHitResult* Contact)
{
    if (!IsValid(Shooter) || Shooter->GetWorld()!=GetWorld()) return false;
    if (Contact) return TakeDamage(Damage,FPointDamageEvent(Damage,*Contact,-Contact->ImpactNormal,nullptr),
        Shooter->GetController(),Shooter)>0.f;
    return TakeDamage(Damage,FDamageEvent(),Shooter->GetController(),Shooter)>0.f;
}

float ATowerSerpent::TakeDamage(float Amount,const FDamageEvent& Event,AController*,AActor* Causer)
{
    if (IsRepelled() || !CanBeDamaged() || Amount<=0.f || !FMath::IsFinite(Amount)) return 0.f;
    const float Taken=FMath::Min(Health,Amount);
    Health-=Taken;
    const auto* Contact=Event.IsOfType(FPointDamageEvent::ClassID)
        ? &static_cast<const FPointDamageEvent&>(Event).HitInfo : nullptr;
    UMonsterBlood::Spray(this,EBloodTint::Viper,GetAimPoint(),
        IsValid(Causer) ? Causer->GetActorLocation() : GetActorLocation(),2.4f,Contact);
    Recoil=1.f;
    if (IsRepelled())
    {
        Phase=EPhase::Repelled;
        UAshFarmAudio::Death(this,EMonsterVoice::Colossus,SpireViper::VoicePitch,GetAimPoint()-GetActorLocation());
        Time=0.f;
        PoisonTicks=0;
        Warning->SetHiddenInGame(true);
        Spit->SetHiddenInGame(true);
        Impact->SetHiddenInGame(true);
        Mist->SetHiddenInGame(true);
        SetActorEnableCollision(false);
        SetActorTickInterval(0.f);
        auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
        if (PC && PC->Terminal) PC->Terminal->Notify(TEXT("Spire Viper repelled"));
    }
    return Taken;
}
