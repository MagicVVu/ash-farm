#include "CityInfected.h"
#include "NightWatch.h"
#include "ExpeditionCache.h"

#include "CityStreets.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"

namespace Infected
{
    enum EKind { Walker, Runner, Spitter, Brute, KindCount };
    struct FProfile
    {
        const TCHAR* Name;
        const TCHAR* Warning;
        float Scale, HP, Walk, Chase, Reach, Damage, Tell, Rest;
    };
    constexpr FProfile Types[] = {
        {TEXT("Walker"), TEXT("Walker  /  Dodge the bite"),    1.f, 95, 74, 143, 166, 14, .7f, 1.7f},
        {TEXT("Runner"), TEXT("Runner  /  Step sideways"),     .94f, 72, 96, 395, 262, 12, .43f, 1.45f},
        {TEXT("Spitter"),TEXT("Spitter  /  Incoming acid"),   1.03f, 110, 67, 155, 1550, 17, .95f, 2.8f},
        {TEXT("Brute"),  TEXT("Brute  /  Leave the impact zone"), 1.28f, 260, 62, 165, 310, 32, 1.25f, 2.2f}
    };
    enum EJoint { Torso, Head, ArmL, ArmR, ForearmL, ForearmR, ThighL, ThighR, ShinL, ShinR, Count };
    struct FJoint { const TCHAR* Name; int32 Parent; FVector Pivot; };
    // Authoring pivots are in bind-pose centimetres relative to the soles.
    const FJoint Joints[] = {
        {TEXT("Torso"), -1, {0,0,93}}, {TEXT("Head"), Torso, {5,0,151}},
        {TEXT("ArmL"), Torso, {2,-21,141}}, {TEXT("ArmR"), Torso, {2,21,141}},
        {TEXT("ForearmL"), ArmL, {7,-24,110}}, {TEXT("ForearmR"), ArmR, {7,24,110}},
        {TEXT("ThighL"), -1, {0,-10,93}}, {TEXT("ThighR"), -1, {0,10,93}},
        {TEXT("ShinL"), ThighL, {3,-11,51}}, {TEXT("ShinR"), ThighR, {3,11,51}}
    };
    static_assert(UE_ARRAY_COUNT(Joints)==Count && UE_ARRAY_COUNT(Types)==KindCount);

    FString MeshPath(int32 Kind, const FJoint& Joint)
    {
        const FString Id=FString::Printf(TEXT("SM_%s_%s"),Types[Kind].Name,Joint.Name);
        return TEXT("/Game/0_/Combat/Infected/")+Id+TEXT(".")+Id;
    }

    bool RoadFloor(UWorld* World, FVector& P, const FCollisionQueryParams& Query)
    {
        const FVector Up(0,0,44);
        FHitResult Floor;
        if (!World->LineTraceSingleByChannel(Floor,P+Up,P-Up,ECC_Pawn,Query)
            || Floor.bStartPenetrating || Floor.ImpactNormal.Z<.8 || FMath::Abs(Floor.ImpactPoint.Z)>26) return false;
        P.Z=Floor.ImpactPoint.Z+1.5;
        return true;
    }

    bool CanFight(const AFarmPlayerController* PC)
    {
        if (!PC || !PC->Exploring() || PC->IsDriving() || PC->IsJetpackActive() ||
            (PC->Terminal && PC->Terminal->Modal())) return false;
        const auto* Kit=PC->GetExpeditionLoadout();
        return Kit && !Kit->IsDowned() && InfectedStreets::City(PC->GetPawn()->GetActorLocation());
    }
}

ACityInfectedDirector::ACityInfectedDirector()
{
    PrimaryActorTick.bCanEverTick=true;
}

ACityInfectedDirector* ACityInfectedDirector::Find(const UWorld* World)
{
    auto* Registry=World ? World->GetSubsystem<UCityInfectedRegistry>() : nullptr;
    return Registry ? Registry->Director.Get() : nullptr;
}

ACityInfectedDirector* ACityInfectedDirector::Install(UWorld* World)
{
    if (!World || !World->IsGameWorld()) return nullptr;
    auto* Registry=World->GetSubsystem<UCityInfectedRegistry>();
    if (!Registry) return nullptr;
    if (Registry->Director.IsValid()) return Registry->Director.Get();
    auto* Director=World->SpawnActor<ACityInfectedDirector>();
    if (!Director) return nullptr;
    Registry->Director=Director;
    Director->Random.GenerateNewSeed();
    TArray<FSoftObjectPath> Paths;
    for (int32 I=0;I<Infected::KindCount;++I)
        for (const auto& Joint:Infected::Joints) Paths.Emplace(Infected::MeshPath(I,Joint));
    Director->Library=UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths));
    return Director;
}

int32 ACityInfectedDirector::GetActiveCount() const
{
    int32 Live=0;
    for (const auto& Actor:Residents) if (IsValid(Actor) && !Actor->IsDead()) ++Live;
    return Live;
}

FString ACityInfectedDirector::GetWarning() const
{
    const auto* Threat=Danger.Get();
    if (!Threat || Threat->IsDead()) return {};
    if (Threat->Mode==ACityInfected::EMode::Windup || Threat->SpitAge>0.f)
        return Infected::Types[Threat->Kind].Warning;
    return FString::Printf(TEXT("%s  /  Closing in"),Infected::Types[Threat->Kind].Name);
}

void ACityInfectedDirector::Populate(AFarmPlayerController* PC)
{
    if (Residents.Num()>=Limit || (Library && !Library->HasLoadCompleted())) return;
    APawn* Player=PC->GetPawn();
    FVector Camera;
    FRotator Rotation;
    PC->GetPlayerViewPoint(Camera,Rotation);
    const FVector Position=Player->GetActorLocation();
    const int32 Target=FMath::Min(Limit,Residents.Num()+Random.RandRange(2,3));
    const int32 Initial=Residents.Num();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(InfectedRoom),false,Player);
    // Randomise nearby street addresses, then validate actual terrain and standing
    // room. Limit probes per pass, including in sparse outer boroughs.
    for (int32 N=0; N<48 && Residents.Num()<Target; ++N)
    {
        const FVector Offset=FRotator(0,Random.FRandRange(-180,180),0).Vector()*Random.FRandRange(1950,4200);
        FVector Site=InfectedStreets::Snap(Position+Offset,Random.RandRange(0,1)!=0,Random.FRandRange(-215,215));
        const double Range=FVector::Dist2D(Site,Position);
        if (Range<1750 || Range>4800 || !InfectedStreets::Street(Site)) continue;
        if (FVector::DotProduct(Rotation.Vector(),(Site+FVector(0,0,110)-Camera).GetSafeNormal())>.15) continue;
        if (Cooldowns.ContainsByPredicate([Site](const FExclusion& C){ return FVector::Dist2D(C.Location,Site)<1950; })) continue;
        if (Residents.ContainsByPredicate([Site](const ACityInfected* A){ return FVector::Dist2D(A->GetActorLocation(),Site)<330; })) continue;
        if (!Infected::RoadFloor(GetWorld(),Site,Query)) continue;
        if (GetWorld()->OverlapBlockingTestByChannel(Site+FVector(0,0,125),FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeCapsule(48,116),Query)) continue;
        // A shuffled bag guarantees each mutation appears without a fixed order.
        if (Variants.IsEmpty())
            for (int32 I=0; I<Infected::KindCount; ++I) Variants.Insert(I,Random.RandRange(0,I));
        auto* Actor=GetWorld()->SpawnActor<ACityInfected>(Site,FRotator(0,Random.FRandRange(-180,180),0));
        if (!Actor) continue;
        if (!Actor->Configure(Variants.Last(),Random))
        {
            Actor->Destroy();
            break;
        }
        Variants.Pop();
        Residents.Add(Actor);
        ++Spawned;
    }
    NextWave=Residents.Num()>Initial ? Random.FRandRange(5.5f,8.f) : 1.25f;
}

void ACityInfectedDirector::OnDefeat(FVector Position)
{
    ++Defeated;
    // Field salvage lives in the world until collected or the encounter expires.
    if (Defeated%2==0)
    {
        if (auto* Box=GetWorld()->SpawnActor<AExpeditionCache>(Position+FVector(0,0,20),FRotator::ZeroRotator))
        {
            FCombatLootEntry Bundle;
            Bundle.ResourceId="Wood";
            Bundle.Category="Material";
            Bundle.Kind=ECombatLootKind::Supply;
            Bundle.Quantity=2;
            Bundle.DisplayName=FText::FromString(TEXT("Stored timber"));
            Box->Configure("CityTimber",{Bundle});
            Box->SetLifeSpan(180.f);
        }
    }
    Cooldowns.Add({Position,0.f});
    NextWave=FMath::Max(NextWave,7.f);
}

FVector ACityInfectedDirector::Separation(const ACityInfected& Visitor) const
{
    FVector Push=FVector::ZeroVector;
    for (const auto& Other:Residents)
    {
        if (!IsValid(Other) || Other.Get()==&Visitor || Other->IsDead()) continue;
        const FVector Delta=Visitor.GetActorLocation()-Other->GetActorLocation();
        const double D=Delta.Size2D();
        if (D<148.) Push+=Delta.GetSafeNormal2D()*((148.-D)/55.);
    }
    return Push;
}

void ACityInfectedDirector::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (!PC || !PC->GetPawn()) return;
    const float Dt=FMath::Min(.15f,DeltaSeconds/FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this)));
    for (auto& Area:Cooldowns) Area.Age+=Dt;
    Cooldowns.RemoveAllSwap([](const FExclusion& Area){return Area.Age>=32.f;});
    const FVector P=PC->GetPawn()->GetActorLocation();
    const bool bActive=Infected::CanFight(PC);
    // Only the player needs a door lookup. Cache it for the whole group until
    // they move, and narrow the sorted data to the adjacent block first.
    if (bActive && FVector::DistSquared(P,LastDoorSample)>25.*25.)
    {
        PlayerDoor=InfectedStreets::FindDoor(P);
        LastDoorSample=P;
    }
    Danger.Reset();
    double Score=0.;
    for (int32 I=Residents.Num()-1; I>=0; --I)
    {
        auto* Actor=Residents[I].Get();
        if (!IsValid(Actor)) { Residents.RemoveAtSwap(I); continue; }
        const double Range=FVector::Dist2D(P,Actor->GetActorLocation());
        // Only a resident that acquired the survivor out on a city street can
        // cross the no-spawn perimeter. A quiet farm never generates attackers.
        if (Actor->Route==ACityInfected::ERoute::Street && !Actor->IsDead() &&
            Actor->bHasTrail && Actor->Memory>0 && Range<6100. && InfectedStreets::Protected(P))
            if (auto* Watch=ANightWatch::Find(GetWorld())) Watch->FollowIntoFarm(*Actor);
        const bool bPursuer=Actor->Route!=ACityInfected::ERoute::Street && Actor->Route!=ACityInfected::ERoute::Vault;
        if ((bPursuer ? (Range>22000 || Actor->Lost>100.f) : (Range>9300 || FMath::Abs(P.Z)>3800)) || (Actor->IsDead() && Actor->Timer<=0.f))
        {
            Residents.RemoveAtSwap(I);
            Actor->Destroy();
            continue;
        }
        if (!bPursuer && Range>6100 && !Actor->IsDead() && Actor->SpitAge<=0.f) continue;
        Actor->Step(Dt,PC,*this,bActive);
        if (bPursuer && !Actor->IsDead()) Actor->Lost=Range<2800 ? 0.f : Actor->Lost+Dt;
        if ((!bPursuer && !bActive) || Actor->IsDead()) continue;
        const bool bStriking=Actor->Mode==ACityInfected::EMode::Windup || Actor->SpitAge>0.f;
        const double Priority=bStriking ? 5000.-Range : Actor->Mode==ACityInfected::EMode::Pursue ? 2200.-Range : 0.;
        if (Priority>Score) { Danger=Actor; Score=Priority; }
    }
    NextWave=FMath::Max(0.f,NextWave-Dt);
    if (bActive && NextWave<=0.f) Populate(PC);
}

ACityInfected::ACityInfected()
{
    PrimaryActorTick.bCanEverTick=false; // Shared director owns all simulation and culling.
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Footprint")));
    Hitbox=CreateDefaultSubobject<UCapsuleComponent>(TEXT("BodyQuery"));
    Hitbox->SetupAttachment(GetRootComponent());
    Hitbox->InitCapsuleSize(37,89);
    Hitbox->SetRelativeLocation(FVector(0,0,89));
    Hitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Hitbox->SetCollisionObjectType(ECC_WorldDynamic);
    Hitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
    Hitbox->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
    Hitbox->SetCanEverAffectNavigation(false);
    Hitbox->SetGenerateOverlapEvents(false);
}

bool ACityInfected::Configure(int32 InKind, FRandomStream& Random)
{
    Kind=InKind;
    Home=GetActorLocation();
    Health=GetMaxHealth();
    Elapsed=Random.FRandRange(0,8);
    Stride=Random.FRandRange(0,UE_TWO_PI);
    Steering=Random.RandRange(0,1) ? 1.f : -1.f;
    Goal=Home;
    SetActorScale3D(FVector(Infected::Types[Kind].Scale));
    // Raid bodies share one draw batch per variant and joint. Keep individual
    // damage queries and the original health, movement and attack logic.
    if (bRaider) return true;
    for (const auto& Joint:Infected::Joints)
    {
        auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Infected::MeshPath(Kind,Joint));
        if (!Mesh) return false;
        auto* Part=NewObject<UStaticMeshComponent>(this,FName(Joint.Name));
        Part->SetStaticMesh(Mesh);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        const int32 Parent=Joint.Parent;
        Part->SetupAttachment(Parent<0 ? GetRootComponent() : Parts[Parent].Get());
        Part->SetRelativeLocation(Parent<0 ? Joint.Pivot : Joint.Pivot-Infected::Joints[Parent].Pivot);
        Part->RegisterComponent();
        Parts.Add(Part);
    }
    if (Kind==Infected::Spitter)
    {
        Glob=NewObject<UStaticMeshComponent>(this,TEXT("Acid"));
        Glob->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
        Glob->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/0_/Warehouse/Greyline/Materials/M_circuit_cyan.M_circuit_cyan")));
        Glob->SetAbsolute(true,true,true);
        Glob->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Glob->SetCanEverAffectNavigation(false);
        Glob->SetCastShadow(false);
        Glob->SetHiddenInGame(true);
        Glob->RegisterComponent();
    }
    Pose();
    return true;
}

FName ACityInfected::GetVariant() const { return FName(Infected::Types[Kind].Name); }
float ACityInfected::GetMaxHealth() const { return Infected::Types[Kind].HP; }

FName ACityInfected::GetBreachPhase() const
{
    static const FName Labels[]={TEXT("Street"),TEXT("Gate"),TEXT("Approach"),TEXT("Brace"),
        TEXT("Climb"),TEXT("Crest"),TEXT("Drop"),TEXT("Vault"),TEXT("Inside")};
    return Labels[static_cast<uint8>(Route)];
}

FName ACityInfected::GetAction() const
{
    switch (Mode)
    {
        case EMode::Roam: return TEXT("Roam");
        case EMode::Pursue: return TEXT("Pursue");
        case EMode::Windup: return TEXT("Windup");
        case EMode::Recover: return TEXT("Recover");
        default: return TEXT("Dead");
    }
}

void ACityInfected::Enter(EMode NewMode,float Seconds)
{
    Mode=NewMode;
    Timer=Seconds;
    PoseDelay=0;
}

bool ACityInfected::ApplyCombatHit(float Damage,APawn* Shooter)
{
    if (!Shooter || IsDead() || Damage<=0 || !FMath::IsFinite(Damage)) return false;
    auto* PC=Cast<AFarmPlayerController>(Shooter->GetController());
    if (!PC || PC->IsDriving() || PC->IsJetpackActive() || PC->IsIncapacitated()) return false;
    return ApplySupportHit(Damage,Shooter->GetActorLocation());
}

bool ACityInfected::ApplySupportHit(float Damage,FVector Origin)
{
    if (IsDead() || Damage<=0 || !FMath::IsFinite(Damage) || Origin.ContainsNaN()) return false;
    Health=FMath::Max(0.f,Health-Damage);
    if (IsDead())
    {
        Enter(EMode::Dead,2.1f);
        if (Route==ERoute::Crest)
        {
            // Drift clear of the parapet before collapsing, on the nearer side.
            const bool Across=Progress>=.5f;
            Landing=Across ? Landing : Foot;
            Route=ERoute::Drop;
        }
        else if (Route==ERoute::Climb || Route==ERoute::Vault)
        {
            if (Route==ERoute::Climb || Progress<.5f) Landing=Foot;
            Route=ERoute::Drop;
        }
        Hitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        if (Glob) Glob->SetHiddenInGame(true);
        SpitAge=0;
        if (!bRaider)
            if (auto* Director=ACityInfectedDirector::Find(GetWorld())) Director->OnDefeat(GetActorLocation());
    }
    else
    {
        Flinch=.23f;
        Memory=4.f;
        Goal=Origin;
    }
    return true;
}

bool ACityInfected::Sees(const APawn* Pawn) const
{
    FCollisionQueryParams Sight(SCENE_QUERY_STAT(InfectedSight),false,this);
    Sight.AddIgnoredActor(Pawn);
    const FVector Eyes=GetActorLocation()+FVector(0,0,143*Infected::Types[Kind].Scale);
    return !GetWorld()->LineTraceTestByChannel(Eyes,Pawn->GetActorLocation(),ECC_Visibility,Sight);
}

bool ACityInfected::MoveAlong(FVector Heading,float Distance,const FRotator& Facing)
{
    const FVector From=GetActorLocation();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(InfectedMove),false,this);
    const float Scale=Infected::Types[Kind].Scale;
    const FVector Up(0,0,94*Scale);
    const auto Hull=FCollisionShape::MakeCapsule(31*Scale,82*Scale);
    for (float Angle : {0.f,34.f,-34.f,74.f,-74.f,122.f,-122.f})
    {
        const FVector Dir=Heading.RotateAngleAxis(Angle*Steering,FVector::UpVector);
        FVector To=From+Dir*Distance;
        if (Route!=ERoute::Street)
        {
            if (To.X < -19000 || To.X>14200 || FMath::Abs(To.Y)>13000) continue;
        }
        else if (Doorway!=INDEX_NONE)
        {
            // Door routes relax the street mask only. Every step must still
            // fit the enemy capsule, including on the way back outside.
            if (!InfectedStreets::City(To)) continue;
        }
        else if (!InfectedStreets::Street(To,Mode==EMode::Roam?490.:910.)) continue;
        if (!Infected::RoadFloor(GetWorld(),To,Query) || FMath::Abs(To.Z-From.Z)>22) continue;
        if (GetWorld()->SweepTestByChannel(From+Up,To+Up,FQuat::Identity,ECC_Pawn,Hull,Query))
        {
            if (Angle==0.f && Kind==Infected::Walker && (Route==ERoute::Inside || Route==ERoute::Street) &&
                Mode==EMode::Pursue && TryVault(Dir.GetSafeNormal2D())) return true;
            continue;
        }
        // Commit translation and yaw together. Propagate only one root change
        // to the hitbox and the ten articulated meshes on each successful step.
        SetActorLocationAndRotation(To,Facing);
        return true;
    }
    SetActorRotation(Facing);
    Steering*=-1.f;
    WanderTime=0;
    return false;
}

void ACityInfected::Strike(AFarmPlayerController* PC)
{
    const auto& Profile=Infected::Types[Kind];
    ++AttackCount;
    if (Glob)
    {
        const FVector Mouth=GetActorLocation()+GetActorForwardVector()*39.+FVector(0,0,140);
        Glob->SetWorldLocation(Mouth);
        Glob->SetWorldScale3D(FVector(.18));
        Glob->SetHiddenInGame(false);
        GlobVelocity=(LockedAim-Mouth).GetSafeNormal()*1210.;
        SpitAge=1.6f;
        return;
    }
    const FVector P=PC->GetPawn()->GetActorLocation();
    const double Range=FVector::Dist2D(P,GetActorLocation());
    const double Facing=FVector::DotProduct(GetActorForwardVector(),(P-GetActorLocation()).GetSafeNormal2D());
    // Runner commits to a lane, Brute slams in a circle. A player can evade
    // either by moving out of reach or by ducking behind solid cover.
    const bool bAngle=Kind==Infected::Brute || Facing>(Kind==Infected::Runner?.65:.12);
    if (Range<=Profile.Reach && FMath::Abs(P.Z-GetActorLocation().Z)<=200 && bAngle && Sees(PC->GetPawn()))
        PC->GetExpeditionLoadout()->TakeHit(Profile.Damage,this);
}

void ACityInfected::FlyGlob(float Dt,AFarmPlayerController* PC,bool bCanHurt)
{
    if (!Glob || SpitAge<=0.f) return;
    SpitAge-=Dt;
    const FVector From=Glob->GetComponentLocation();
    const FVector To=From+GlobVelocity*Dt;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(InfectedAcid),false,this);
    Query.AddIgnoredActor(PC->GetPawn());
    FHitResult Block;
    const bool bBlocked=GetWorld()->SweepSingleByChannel(Block,From,To,FQuat::Identity,ECC_Visibility,
        FCollisionShape::MakeSphere(9),Query);
    const FVector P=PC->GetPawn()->GetActorLocation();
    const bool bImpact=bCanHurt && FMath::PointDistToSegment(P,From,bBlocked?Block.Location:To)<52 && Sees(PC->GetPawn());
    if (bImpact) PC->GetExpeditionLoadout()->TakeHit(Infected::Types[Kind].Damage,this);
    if (SpitAge<=0 || bImpact || bBlocked || !bCanHurt)
    {
        SpitAge=0;
        Glob->SetHiddenInGame(true);
    }
    else Glob->SetWorldLocation(To);
}

void ACityInfected::Step(float Dt,AFarmPlayerController* PC,ACityInfectedDirector& Director,bool bEngage)
{
    Elapsed+=Dt;
    Timer=FMath::Max(0.f,Timer-Dt);
    PoseDelay-=Dt;
    Flinch=FMath::Max(0.f,Flinch-Dt);
    if (IsDead())
    {
        FallFromWall(Dt);
        if (Timer>1.3f) Pose();
        return;
    }
    if (Route!=ERoute::Street)
    {
        if (auto* Watch=ANightWatch::Find(GetWorld()))
        {
            FlyGlob(Dt,PC,PC->Exploring() && !PC->IsDriving() && !PC->IsJetpackActive() &&
                !PC->IsIncapacitated() && !(PC->Terminal && PC->Terminal->Modal()));
            Watch->StepBreach(*this,Dt,PC);
            if (PoseDelay<=0.f) { Pose(); PoseDelay=.033f; }
            return;
        }
        Route=ERoute::Street;
    }
    FlyGlob(Dt,PC,bEngage);
    APawn* Pawn=PC->GetPawn();
    const FVector Here=GetActorLocation();
    const FVector P=Pawn->GetActorLocation();
    const double Range=FVector::Dist2D(Here,P);
    const auto& Type=Infected::Types[Kind];
    Speed=0.f;
    if (!bEngage)
    {
        if (Mode!=EMode::Roam) { Enter(EMode::Roam,0); WanderTime=Memory=0; }
        if (Glob) Glob->SetHiddenInGame(true);
    }
    if (Mode==EMode::Windup)
    {
        if (Kind==Infected::Runner && Timer<.18f && Range>108.)
            MoveAlong(GetActorForwardVector(),FMath::Min(660.f*Dt,float(Range-108.)),GetActorRotation());
        if (Glob)
        {
            Glob->SetHiddenInGame(false);
            Glob->SetWorldLocation(Here+GetActorForwardVector()*39.+FVector(0,0,140));
            Glob->SetWorldScale3D(FVector(.07+.14*(1.-Timer/Type.Tell)));
        }
        if (Timer<=0)
        {
            Strike(PC);
            Enter(EMode::Recover,Type.Rest);
        }
    }
    else if (Mode!=EMode::Recover || Timer<=0)
    {
        const bool bSeen=bEngage && Range<=3850. && FMath::Abs(P.Z-Here.Z)<245 && Sees(Pawn);
        const int32 Entrance=Director.PlayerDoor;
        // An unseen player standing behind a wall cannot attract a new pursuer.
        // On losing a recent target at a threshold, search just inside that
        // entrance. Reacquire actual sight before aiming or dealing damage.
        if (bEngage && Entrance!=INDEX_NONE && Entrance!=Doorway && (bSeen || Memory>0.f))
        {
            const auto& Door=InfectedStreets::Doors[Entrance];
            if (bSeen || FVector::Dist2D(Goal,Door.Centre())<840.)
            {
                Doorway=Entrance;
                if (!bSeen) Goal=Door.Centre()+Door.Inward()*245.;
                Memory=FMath::Min(18.f,4.f+float(FVector::Dist2D(Here,Door.Centre()))/Type.Chase);
            }
        }
        if (bSeen) { bHasTrail=true; Memory=FMath::Max(Memory,3.5f); Goal=P; }
        else Memory=FMath::Max(0.f,Memory-Dt);
        if (bSeen && Range<=Type.Reach)
        {
            LockedAim=P;
            SetActorRotation(FRotator(0,(P-Here).Rotation().Yaw,0));
            Enter(EMode::Windup,Type.Tell);
        }
        else
        {
            const bool bChasing=Memory>0.f && bEngage;
            if (Mode!=EMode::Roam && !bChasing) WanderTime=0;
            Mode=bChasing ? EMode::Pursue : EMode::Roam;
            WanderTime-=Dt;
            if (!bChasing && (WanderTime<=0.f || FVector::Dist2D(Goal,Here)<70.))
            {
                const FVector Offset=FRotator(0,Director.Random.FRandRange(-180,180),0).Vector()*880.;
                Goal=InfectedStreets::Snap(Home+Offset,InfectedStreets::Street(Home+FVector(380,0,0),300.),Director.Random.FRandRange(-180,180));
                WanderTime=Director.Random.FRandRange(3,8);
            }
            FVector Target=Goal;
            double Spread=1.;
            if (Doorway!=INDEX_NONE)
            {
                const auto& Door=InfectedStreets::Doors[Doorway];
                const bool bEntering=bChasing && Door.Along(Goal)>=-24;
                if (!bEntering && InfectedStreets::Street(Here,490.))
                {
                    Doorway=INDEX_NONE;
                    WanderTime=0.f;
                }
                else
                {
                    // Return via the same lintel after losing the trail. Keep
                    // the aisle centred so two pursuers cannot steer each
                    // other into the jambs of a narrow shop.
                    const FVector Outside=Door.Centre()-Door.Inward()*(Door.Approach+620.);
                    Target=Door.Waypoint(Here,bChasing ? Goal : Outside,bEntering);
                    if (FMath::Abs(Door.Along(Here))<Door.Approach+155) Spread=.05;
                }
            }
            const FVector Aim=((Target-Here).GetSafeNormal2D()+Director.Separation(*this)*Spread).GetSafeNormal2D();
            if (!Aim.IsNearlyZero())
            {
                const FRotator Facing=FMath::RInterpConstantTo(GetActorRotation(),Aim.Rotation(),Dt,Kind==Infected::Runner?415.f:210.f);
                const float Desired=bChasing ? Type.Chase : Type.Walk;
                if (MoveAlong(Aim,Desired*Dt,Facing)) Speed=Desired;
            }
        }
    }
    Stride+=Speed*Dt*.042f/Type.Scale;
    if (PoseDelay<=0.f) { Pose(); PoseDelay=Range>2500.? .084f : .024f; }
}

UStaticMesh* ACityInfected::RaidMesh(int32 Variant,int32 JointIndex)
{
    static_assert(JointCount==Infected::Count);
    return LoadObject<UStaticMesh>(nullptr,*Infected::MeshPath(Variant,Infected::Joints[JointIndex]));
}

void ACityInfected::Pose(TArray<FTransform>* Batch)
{
    using namespace Infected;
    if (!Batch && Parts.Num()!=Count) return;
    FTransform J[Count];
    for (int32 I=0;I<Count;++I)
    {
        const int32 Parent=Joints[I].Parent;
        J[I].SetTranslation(Parent<0 ? Joints[I].Pivot : Joints[I].Pivot-Joints[Parent].Pivot);
    }
    const auto& Type=Types[Kind];
    const float Fall=IsDead()?FMath::SmoothStep(0.f,.67f,2.1f-Timer):0.f;
    const float StepSize=FMath::Clamp(Speed/Type.Chase,0.f,1.f);
    const float Swing=FMath::Sin(Stride);
    const float Breath=FMath::Sin(Elapsed*2.7f);
    const float Crouch=Mode==EMode::Windup?1.f-Timer/Type.Tell:0.f;
    const float Attack=Mode==EMode::Recover ? FMath::Max(0.f,1.f-(Type.Rest-Timer)*2.5f) : 0.f;
    const float Hunch=Kind==Runner?27.f:Kind==Brute?17.f:Kind==Spitter?14.f:10.f;
    const float Draw=(Kind==Brute?148.f:Kind==Runner?-34.f:41.f)*Crouch;
    const float Hit=Flinch/.23f;
    const float Drop=Fall*74 + FMath::Abs(Swing)*StepSize*4 + Crouch*7 + Attack*(Kind==Brute?24:6);
    auto Rotate=[&J](int32 Index,float Pitch,float Yaw=0.f,float Roll=0.f)
    {
        J[Index].SetRotation(FRotator(Pitch,Yaw,Roll).Quaternion());
    };
    J[Torso].SetTranslation(FVector(0,0,93.-Drop+Breath*1.35));
    Rotate(Torso,FMath::Lerp(-Hunch+Breath*2+Hit*16+Crouch*13-Attack*29,87.f,Fall),Swing*StepSize*9,Hit*12+Breath*3);
    Rotate(Head,Hunch*.55f+Breath*5-Hit*16-Attack*9,FMath::Sin(Elapsed)*11,Kind==Walker?14.f:0.f);
    for (int32 Side=0;Side<2;++Side)
    {
        const float S=Side?1.f:-1.f;
        const float Gait=Swing*S*StepSize;
        const float Knee=FMath::Max(0.f,FMath::Cos(Stride)*S)*StepSize;
        const float Reach=Kind==Walker?(Side?63.f:41.f):Kind==Brute?13.f:Kind==Spitter?29.f:16.f;
        const float Slash=Kind==Brute?94.f:Kind==Spitter?47.f:116.f;
        Rotate(ArmL+Side,FMath::Lerp(Reach-Gait*34+Draw+Attack*(Slash-Reach),-22.f,Fall),S*8,S*(12+23*Crouch));
        Rotate(ForearmL+Side,18+FMath::Abs(Gait)*29+Hit*30+(Kind==Runner?42.f:0.f)-Attack*15);
        J[ThighL+Side].AddToTranslation(FVector(0,0,-Drop));
        Rotate(ThighL+Side,FMath::Lerp(6+Gait*31+Knee*19+Crouch*14+Attack*21,81.f,Fall),0,S*3);
        Rotate(ShinL+Side,-11-Knee*48-Crouch*32-Attack*32-Fall*7);
    }
    if (!IsDead() && (Route==ERoute::Climb || Route==ERoute::Crest || Route==ERoute::Brace ||
        Route==ERoute::Vault || Route==ERoute::Drop))
    {
        const bool Support=Route==ERoute::Brace;
        const bool Descend=Route==ERoute::Drop;
        const float Pull=Route==ERoute::Crest || Route==ERoute::Vault ? FMath::Sin(Progress*UE_PI) : 0.f;
        const float Lift=Support ? 0.f : FMath::Sin(Progress*UE_TWO_PI*2.f);
        const double Bend=Support ? 24. : Pull*16.;
        J[Torso].SetTranslation(FVector(0,0,93.-Bend));
        Rotate(Torso,Support?-26.f:Descend?-8.f:-14.f-42*Pull,9*Lift,5*Lift);
        Rotate(Head,20+Pull*18);
        for (int32 Side=0;Side<2;++Side)
        {
            const float S=Side?1.f:-1.f;
            const float Cycle=S*Lift;
            Rotate(ArmL+Side,Support?117.f:Descend?55.f:134+Cycle*29-Pull*76,0,S*(Descend?54.f:11.f));
            Rotate(ForearmL+Side,Support?20.f:22-Cycle*15);
            J[ThighL+Side].SetTranslation(FVector(0,S*10,93.-Bend));
            Rotate(ThighL+Side,Support?49.f:Descend?31.f:48-Cycle*37+Pull*(42+18*S),0,S*9);
            Rotate(ShinL+Side,Support?-72.f:Descend?-42.f:-61+Cycle*37);
        }
    }
    for (int32 I=0;I<Count;++I)
    {
        if (!Batch) Parts[I]->SetRelativeTransform(J[I]);
        else
        {
            const int32 Parent=Joints[I].Parent;
            J[I]*=Parent<0 ? GetActorTransform() : J[Parent];
            Batch[I].Add(J[I]);
        }
    }
}
