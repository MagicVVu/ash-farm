#include "NightWatch.h"
#include "ItemFoley.h"
#include "AshFarmFoley.h"
#include "CityInfected.h"
#include "FarmPlayerController.h"
#include "FarmSeason.h"
#include "FarmTerminal.h"
#include "AshFarmInventorySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Engine/StreamableManager.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"
#include "FarmGate.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace WatchRules
{
    constexpr int32 Limit=8;
    constexpr int32 Strength[]={80,112,144};
    static FIntPoint Cell(FVector P)
    {
        return {FMath::FloorToInt32(P.X/112.),FMath::FloorToInt32(P.Y/112.)};
    }
    static UAshFarmInventorySubsystem* Stock(UWorld* W)
    {
        auto* Session=W ? W->GetGameInstance() : nullptr;
        return Session ? Session->GetSubsystem<UAshFarmInventorySubsystem>() : nullptr;
    }
    static bool Floor(UWorld* W,FVector& At)
    {
        FHitResult Hit;
        const FVector Up(0,0,62);
        At.Z=0;
        if (!W->LineTraceSingleByChannel(Hit,At+Up,At-Up,ECC_Pawn) ||
            Hit.bStartPenetrating || Hit.ImpactNormal.Z<.93 || FMath::Abs(Hit.ImpactPoint.Z)>26) return false;
        At.Z=Hit.ImpactPoint.Z+1.5;
        return true;
    }
}
ANightWatch::ANightWatch()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickInterval=.033f;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RaidOrigin")));
}
ANightWatch* ANightWatch::Find(const UWorld* W)
{
    auto* Registry=W ? W->GetSubsystem<UCityInfectedRegistry>() : nullptr;
    return Registry ? Registry->Watch.Get() : nullptr;
}
void ANightWatch::Install(UWorld* W,bool Estate)
{
    auto* Registry=W ? W->GetSubsystem<UCityInfectedRegistry>() : nullptr;
    if (!Registry || Registry->Watch.IsValid()) return;
    if (auto* Watch=W->SpawnActor<ANightWatch>())
    {
        Watch->Sign=Estate ? -1 : 1;
        Watch->Gate=Estate ? FVector(-9110,0,0) : FVector(4930,650,0);
        if (Estate)
        {
            Watch->South=AFarmGate::Install(W,false);
            Watch->North=AFarmGate::Install(W,true);
        }
        // Matched to the two truss posts. Cross the beams to separate dark
        // silhouettes at night without casting hundreds of dynamic shadows.
        if (Estate)
            for (int32 Side:{-1,1})
            {
                auto* Lamp=NewObject<USpotLightComponent>(Watch);
                Lamp->SetupAttachment(Watch->GetRootComponent());
                Lamp->SetRelativeLocation(Watch->Gate+FVector(-80,Side*465,596));
                Lamp->SetRelativeRotation(FVector(-2040,-Side*640,-510).Rotation());
                Lamp->SetIntensityUnits(ELightUnits::Candelas);
                Lamp->SetIntensity(Side<0?2350.f:1800.f);
                Lamp->SetLightColor(Side<0?FLinearColor(.30f,.60f,1.f):FLinearColor(1.f,.47f,.20f));
                Lamp->SetAttenuationRadius(5900.f);
                Lamp->SetInnerConeAngle(10.f);
                Lamp->SetOuterConeAngle(28.f);
                Lamp->SetCastShadows(false);
                Lamp->SetVisibility(false);
                Lamp->RegisterComponent();
                Watch->Floods.Add(Lamp);
            }
        Registry->Watch=Watch;
    }
}

FString ANightWatch::SiteError(FVector Location,bool Laser) const
{
    if (Location.ContainsNaN() || FMath::Abs(Location.Z)>30 || Location.X < -10600 ||
        Location.X>6400 || FMath::Abs(Location.Y)>3780) return TEXT("Choose level ground inside the farm or gate apron");
    if (Battery.Num()>=WatchRules::Limit) return TEXT("Eight units deployed  /  Pack one first");
    if ((FMath::Abs(Location.X-Gate.X)<1900 && FMath::Abs(Location.Y-Gate.Y)<310) ||
        (North && FMath::Abs(Location.X-4930)<1900 && FMath::Abs(Location.Y-650)<310))
        return TEXT("Keep the gate lane clear");
    FVector Base=Location;
    if (!WatchRules::Floor(GetWorld(),Base) || FMath::Abs(Base.Z-Location.Z)>15 ||
        GetWorld()->OverlapBlockingTestByChannel(Base+FVector(0,0,93),FQuat::Identity,
            ECC_Pawn,FCollisionShape::MakeBox(FVector(62,62,86)))) return TEXT("Clear a flat 1.25 m pad");
    for (AWatchGun* Gun:Battery)
        if (IsValid(Gun) && FVector::DistSquared2D(Location,Gun->GetActorLocation())<200.*200.)
            return TEXT("Leave 2 m between mounts");
    auto* Depot=WatchRules::Stock(GetWorld());
    if (!Depot || Depot->GetQuantity("Materials")<AWatchGun::Cost(Laser)) return TEXT("Not enough materials");
    return {};
}

bool ANightWatch::Deploy(FVector Location,bool Laser)
{
    if (bBusy || !SiteError(Location,Laser).IsEmpty()) return false;
    TGuardValue<bool> InTransaction(bBusy,true);
    if (!WatchRules::Floor(GetWorld(),Location)) return false;
    auto* Gun=GetWorld()->SpawnActor<AWatchGun>(Location,FRotator(0,Sign<0?180:0,0));
    if (!Gun) return false;
    Gun->Assemble(Laser,false);
    Battery.Add(Gun);
    const int32 Cost=AWatchGun::Cost(Laser);
    auto* Depot=WatchRules::Stock(GetWorld());
    if (!Depot || Depot->GetQuantity("Materials")<Cost || Depot->RemoveResource("Materials",Cost)!=Cost)
    {
        Battery.RemoveSingleSwap(Gun);
        Gun->Destroy();
        return false;
    }
    UAshFarmFoley::At(this, TEXT("TurretMount"), Location, .65f, Laser ? 1.08f : .94f);
    return true;
}

bool ANightWatch::Pack(AWatchGun* Gun)
{
    if (bBusy || !IsValid(Gun) || !Battery.Contains(Gun)) return false;
    TGuardValue<bool> InTransaction(bBusy,true);
    auto* Depot=WatchRules::Stock(GetWorld());
    const int32 Cost=AWatchGun::Cost(Gun->IsLaser());
    if (!Depot || Depot->GetRoomFor("Materials")<Cost || Depot->AddResource("Materials",Cost)!=Cost) return false;
    Battery.RemoveSingleSwap(Gun);
    UAshFarmFoley::At(this, TEXT("TurretPack"), Gun->GetActorLocation(), .58f, Gun->IsLaser() ? 1.08f : .94f);
    Gun->Destroy();
    return true;
}

AFarmGate* ANightWatch::GetFarmGate(bool bNorth) const
{
    return bNorth ? North.Get() : South.Get();
}

float ANightWatch::GetGateHealth() const
{
    return South ? South->GetIntegrity() : Integrity;
}

bool ANightWatch::Restore()
{
    if (South) return South->Restore();
    auto* Depot=WatchRules::Stock(GetWorld());
    if (bBusy || !Depot || Integrity>=100 || Depot->GetQuantity("Materials")<2) return false;
    TGuardValue<bool> InTransaction(bBusy,true);
    if (Depot->RemoveResource("Materials",2)!=2) return false;
    Integrity=100;
    ItemFoley::Use(this,"Materials");
    return true;
}

int32 ANightWatch::GetRaiders() const
{
    int32 Live=0;
    for (const auto& Ref:Horde) if (IsValid(Ref) && !Ref->IsDead()) ++Live;
    return Live;
}
void ANightWatch::Notice(const FString& Text)
{
    if (auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController()); PC && PC->Terminal)
        PC->Terminal->Notify(Text);
}

FString ANightWatch::Status() const
{
    const auto* State=GetWorld()->GetGameState<AFarmSeason>();
    if (!State) return {};
    const bool UnderAttack=!Alert.IsEmpty() && GetWorld()->GetTimeSeconds()<NextReport+2.;
    if (State->Minute>=1140 && State->Minute<1200)
        return TEXT("19:00   /   Gates lock at 20:00   /   T   Deploy sentries");
    if (!bRaid && !UnderAttack && GetGateHealth()>=100 && (!North || North->GetIntegrity()>=100)) return {};
    FString Health=North ? FString::Printf(TEXT("SOUTH %d%%    NORTH %d%%"),FMath::CeilToInt(GetGateHealth()),
        FMath::CeilToInt(North->GetIntegrity())) : FString::Printf(TEXT("NORTH %d%%"),FMath::CeilToInt(Integrity));
    if (UnderAttack) return Health+TEXT("    /    ")+Alert;
    if (bRaid) return Health+FString::Printf(TEXT("    /    WAVE %d / 3    /    %d incoming    /    %d guns"),
        Wave,GetRaiders()+Pending,Battery.Num());
    return Health+TEXT("    /    Build   Repair gate");
}

bool ANightWatch::PrepareMeshes(int32 Kind)
{
    constexpr int32 Count=ACityInfected::JointCount;
    const int32 Base=Kind*Count;
    if (Batches.Num()<Base+Count)
    {
        Batches.SetNum(Base+Count);
        Poses.SetNum(Base+Count);
    }
    if (Batches[Base+Count-1]) return true;
    for (int32 I=0;I<Count;++I)
    {
        if (Batches[Base+I]) continue;
        auto* Mesh=ACityInfected::RaidMesh(Kind,I);
        if (!Mesh) return false;
        auto* Group=NewObject<UInstancedStaticMeshComponent>(this);
        Group->SetupAttachment(GetRootComponent());
        Group->SetMobility(EComponentMobility::Movable);
        Group->SetCanEverAffectNavigation(false);
        Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Group->SetGenerateOverlapEvents(false);
        Group->SetCastShadow(I<2); // silhouette shadows, not ten shadow casters per body
        Group->SetStaticMesh(Mesh);
        Group->RegisterComponent();
        Batches[Base+I]=Group;
    }
    return true;
}

void ANightWatch::UpdateMeshes(bool Show)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(NightWatch_Draw);
    uint32 Lit=0;
    if (Show && !Horde.IsEmpty())
    {
        Lit=3;
        for (const ACityInfected* E:Horde)
        {
            if (E->IsDead() || E->Route==ACityInfected::ERoute::Gate || E->Route==ACityInfected::ERoute::Inside) continue;
            for (int32 I=0;I<FMath::Min(AssaultPanels,8);++I)
                if (E->Foot==Walls[I].Foot) { Lit|=1u<<(I+2); break; }
        }
    }
    for (int32 I=0;I<Floods.Num();++I) Floods[I]->SetVisibility((Lit&(1u<<I))!=0);
    for (auto& Buffer:Poses) Buffer.Reset();
    if (Show)
        for (ACityInfected* Enemy:Horde)
            Enemy->Pose(Poses.GetData()+Enemy->Kind*ACityInfected::JointCount);
    for (int32 I=0;I<Batches.Num();++I)
    {
        auto* Group=Batches[I].Get();
        if (!Group) continue;
        const auto& Buffer=Poses[I];
        if (Buffer.IsEmpty())
        {
            if (Group->GetInstanceCount()) Group->ClearInstances();
            continue;
        }
        while (Group->GetInstanceCount()>Buffer.Num()) Group->RemoveInstance(Group->GetInstanceCount()-1);
        for (int32 J=Group->GetInstanceCount();J<Buffer.Num();++J)
            Group->AddInstance(Buffer[J],true);
        Group->BatchUpdateInstancesTransforms(0,Buffer,true,true,true);
    }
}

bool ANightWatch::SpawnRaider()
{
    const auto* City=ACityInfectedDirector::Find(GetWorld());
    if (!City || (City->Library && !City->Library->HasLoadCompleted())) return false;
    // Each group has a fixed destination, even if a blocked spawn needs several tries.
    // Send 3 in 10 to the wings. Later waves include groups of six ladder builders.
    const int32 Index=WatchRules::Strength[Wave-1]-Pending;
    const int32 Team=Index/20;
    const bool Flank=South && AssaultPanels>0 && SpawnMisses<4 && Index%20<6 && Team*6+Index%20<FMath::RoundToInt(WatchRules::Strength[Wave-1]*.30f);
    const int32 Panel=Flank ? Team%AssaultPanels : INDEX_NONE;
    const int32 Kind=Flank ? (Wave==1 || Index%20==5 ? 1:0) :
        Wave>1 && Index%(Wave==2?12:7)==6 ? 3 : RaidRandom.FRand()<.23f?1:0;
    if (!PrepareMeshes(Kind)) return false;
    const FVector Up(0,0,121);
    for (int32 Try=0;Try<8;++Try)
    {
        const int32 Seat=Slot++%180;
        const int32 File=Seat%9;
        const double Depth=2150.+Seat/9*164.+RaidRandom.FRandRange(-68,68);
        const double Y=(File-4)*105.+RaidRandom.FRandRange(-64,64);
        FVector Site=Gate+FVector(Sign*Depth,Y,0);
        FVector Lane=Gate+FVector(Sign*300,FMath::Clamp(Y,-244.,244.),0);
        if (Flank)
        {
            const FWall& Wall=Walls[Panel];
            Lane=Wall.Foot;
            Site=Lane-Wall.Inward*RaidRandom.FRandRange(840,2290)+
                FVector::CrossProduct(Wall.Inward,FVector::UpVector)*Y;
        }
        if (!WatchRules::Floor(GetWorld(),Site)) continue;
        // A parked tank may block every straight shot. Validate a short
        // exit and let the column re-route instead of stalling this wave.
        const FVector Exit=SpawnMisses<4 ? Lane : Site+(Lane-Site).GetSafeNormal2D()*105.;
        if (GetWorld()->SweepTestByChannel(Site+Up,Exit+Up,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(39,103))) continue;
        if (Horde.ContainsByPredicate([Site](const ACityInfected* A){
            return IsValid(A) && !A->IsDead() && FVector::DistSquared2D(A->GetActorLocation(),Site)<78.*78.;
        })) continue;
        auto* Enemy=GetWorld()->SpawnActor<ACityInfected>(Site,(Lane-Site).GetSafeNormal2D().Rotation());
        if (!Enemy) continue;
        Enemy->bRaider=true;
        if (!Enemy->Configure(Kind,RaidRandom)) { Enemy->Destroy(); return false; }
        Enemy->GateOffset=FMath::Clamp(Y*.55+RaidRandom.FRandRange(-85,85),-240.,240.);
        Approach(*Enemy,Panel);
        Enemy->MarchRate=RaidRandom.FRandRange(.82f,1.16f);
        Horde.Add(Enemy);
        ++Arrivals;
        return true;
    }
    return false;
}

void ANightWatch::StepRaid(ACityInfected& Enemy,float Dt,AFarmPlayerController* PC)
{
    Enemy.Elapsed+=Dt;
    Enemy.Timer=FMath::Max(0.f,Enemy.Timer-Dt);
    Enemy.Flinch=FMath::Max(0.f,Enemy.Flinch-Dt);
    if (Enemy.IsDead()) { Enemy.FallFromWall(Dt); return; }
    Enemy.RaidAge+=Dt;
    StepBreach(Enemy,Dt,PC);
}

void ANightWatch::Disperse()
{
    for (ACityInfected* A:Horde) if (IsValid(A)) A->Destroy();
    Horde.Reset();
    UpdateMeshes(false);
    CellHeads.Reset();
    MarchTime=0;
    Pending=0;
    bRaid=false;
}
void ANightWatch::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* State=GetWorld()->GetGameState<AFarmSeason>();
    auto* PC=Cast<AFarmPlayerController>(GetWorld()->GetFirstPlayerController());
    if (!State || !PC || !State->Result.IsNone()) return;
    PathBudget=3;
    if (Paths.Num()>512) Paths.Reset();
    const int32 Minute=State->Minute;
    const int32 ThisNight=State->Day-(Minute<360?1:0);
    // Keep the midnight wave in the same night even when the calendar rolls over.
    if (Minute>=360 && Minute<1200)
    {
        if (bRaid || Horde.Num()) Disperse();
        if (!Battery.IsEmpty())
        {
            const auto* City=ACityInfectedDirector::Find(GetWorld());
            for (AWatchGun* Gun:Battery) if (IsValid(Gun)) Gun->Track(DeltaSeconds,City?City->Residents:Horde);
        }
        return;
    }
    if (ThisNight<1) return;
    if (Night!=ThisNight)
    {
        Disperse();
        Night=ThisNight;
        Wave=0;
        Arrivals=0;
        Peak=0;
        Walls.Reset();
    }
    const int32 Due=Minute<360 ? 3 : Minute<1320 ? 1 : 2;
    if (Wave<Due && !bRaid)
    {
        ++Wave;
        if (South) SurveyWalls();
        SpawnMisses=0;
        Pending=WatchRules::Strength[Wave-1];
        Slot=Peak=0;
        RaidRandom.Initialize(391*Night+Wave);
        Interval=0;
        bRaid=true;
        Notice(FString::Printf(TEXT("Night watch   /   Wave %d   /   %d infected"),Wave,Pending));
    }
    const float Dt=FMath::Min(.15f,DeltaSeconds/FMath::Max(.01f,UGameplayStatics::GetGlobalTimeDilation(this)));
    TRACE_CPUPROFILER_EVENT_SCOPE(NightWatch_Raid);
    if (Pending>0 && (Interval-=Dt)<=0)
    {
        // The watch ticks at 30 Hz. Spread arrivals across consecutive
        // ticks without changing each wave's roster or flank assignments.
        for (int32 I=0;I<4 && Pending>0;++I)
        {
            if (!SpawnRaider()) { ++SpawnMisses; break; }
            SpawnMisses=0;
            --Pending;
        }
        Interval=.03f;
        Peak=FMath::Max(Peak,GetRaiders());
    }
    // Remote players still need a live gate, sentries and hittable enemies.
    // Only skip the render work and lower the cadence of the march.
    FVector Eye;
    FRotator View;
    PC->GetPlayerViewPoint(Eye,View);
    const double Range=FVector::DistSquared(Eye,Gate);
    const bool VisibleRange=Range<22000.*22000.;
    MarchTime+=Dt;
    if (MarchTime>=(Range<8600.*8600.? .032f : .098f))
    {
        const float MarchDt=MarchTime;
        MarchTime=0;
        CellHeads.Reset();
        // Only link the living after swap-removals. Reverse iteration can
        // otherwise leave stale indices pointing past the end of the array.
        for (int32 I=Horde.Num()-1;I>=0;--I)
        {
            auto* A=Horde[I].Get();
            if (!IsValid(A) || (A->IsDead() && A->Timer<=0) || A->RaidAge>=68.f+FMath::Min(6.f,A->AttackCount*.35f))
            {
                if (IsValid(A)) { if (A->IsDead()) ++Kills; A->Destroy(); }
                Horde.RemoveAtSwap(I);
            }
        }
        for (int32 I=0;I<Horde.Num();++I)
        {
            auto* A=Horde[I].Get();
            if (A->IsDead()) continue;
            int32& First=CellHeads.FindOrAdd(WatchRules::Cell(A->GetActorLocation()),INDEX_NONE);
            A->NextInCell=First;
            First=I;
        }
        for (ACityInfected* Enemy:Horde) StepRaid(*Enemy,MarchDt,PC);
        if (bRaid) UpdateMeshes(VisibleRange);
    }
    if (!Battery.IsEmpty())
    {
        TArray<TObjectPtr<ACityInfected>> Targets=Horde;
        if (const auto* City=ACityInfectedDirector::Find(GetWorld())) Targets.Append(City->Residents);
        for (AWatchGun* Gun:Battery) if (IsValid(Gun)) Gun->Track(Dt,Targets);
    }
    if (!bRaid) return;
    if (Pending==0 && Horde.IsEmpty())
    {
        bRaid=false;
        Notice(FString::Printf(TEXT("Night watch   /   Wave %d ended"),Wave));
    }
}
