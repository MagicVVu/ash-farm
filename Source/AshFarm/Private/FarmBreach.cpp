#include "NightWatch.h"
#include "CityInfected.h"
#include "FarmDisaster.h"
#include "Components/SpotLightComponent.h"
#include "FarmGate.h"
#include "FarmPlayerController.h"
#include "FarmTerminal.h"
#include "Farmstead.h"
#include "HandPump.h"
#include "PlantBed.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"

namespace Breach
{
    // Match the footprint used by CityInfected::MoveAlong. Visibility queries
    // are for combat only; Pawn sweeps include gates and parked vehicles.
    static bool Clear(UWorld* W,FVector From,FVector To,float Scale=1.f)
    {
        const FVector Up(0,0,94*Scale);
        return !W->SweepTestByChannel(From+Up,To+Up,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(31*Scale,82*Scale));
    }

    static bool Stand(UWorld* W,FVector& At)
    {
        FHitResult Floor;
        FVector P(At.X,At.Y,0);
        const FVector Up(0,0,52);
        if (!W->LineTraceSingleByChannel(Floor,P+Up,P-Up,ECC_Pawn) || Floor.bStartPenetrating ||
            Floor.ImpactNormal.Z<.8 || FMath::Abs(Floor.ImpactPoint.Z)>26) return false;
        At=Floor.ImpactPoint+FVector(0,0,1.5);
        return Clear(W,At,At+FVector(0,0,1));
    }

    static FVector Edge(AActor* Target,FVector Here)
    {
        const FVector P=Target->GetActorLocation();
        const FVector Half=Target->IsA<APlantBed>() ? Farmstead::WorkingExtent(Target) : FVector(80,80,0);
        return FVector(FMath::Clamp(Here.X,P.X-Half.X,P.X+Half.X),
            FMath::Clamp(Here.Y,P.Y-Half.Y,P.Y+Half.Y),0);
    }
}

void ANightWatch::SurveyWalls()
{
    Walls.Reset();
    auto Probe=[this](FVector Panel,FVector Inward)
    {
        // Sample the collision wall at this panel. The non-colliding gold
        // crenellations of SM_Curtain stand another 158 cm above the hull.
        UWorld* W=GetWorld();
        FHitResult Wall;
        if (!W->LineTraceSingleByChannel(Wall,Panel+FVector(0,0,2020),Panel,ECC_Pawn) ||
            Wall.bStartPenetrating || Wall.ImpactNormal.Z<.8 || Wall.ImpactPoint.Z<300.) return;
        const float Lip=float(Wall.ImpactPoint.Z)+170.f;
        FVector Foot=Panel-Inward*156., Landing=Panel+Inward*175.;
        const FVector Top(Foot.X,Foot.Y,Lip),Across(Landing.X,Landing.Y,Lip);
        if (!Breach::Stand(W,Foot) || !Breach::Stand(W,Landing) ||
            !Breach::Clear(W,Foot-Inward*265.,Foot) || !Breach::Clear(W,Foot,Top) ||
            !Breach::Clear(W,Top,Across) || !Breach::Clear(W,Across,Landing)) return;
        Walls.Add(FWall{Foot,Inward,Landing,Lip});
    };
    // Visit both wings before reusing a wall. Avoid the dragon tower bases,
    // piers at the panel seams, the gate aprons and the north command deck.
    for (int32 I : {2,4,0,3})
    {
        for (int32 S : {-1,1})
            Probe(FVector(-9110,S*(1655.+I*417.),0),FVector(1,0,0));
        for (int32 S : {-1,1})
            Probe(FVector(-8900+(I+3)*400,S*3970,0),FVector(0,-S,0));
    }
    const int32 SouthCount=Walls.Num();
    for (int32 I=9;I<34;I+=2)
        for (int32 S : {-1,1}) Probe(FVector(-8900+I*400,S*3970,0),FVector(0,-S,0));
    for (int32 S : {-1,1})
        for (int32 I=3;I<=7;++I)
            Probe(FVector(4930,650+S*(480.+(I+.5)*(3330.-S*650.)/9.),0),FVector(-1,0,0));
    AssaultPanels=SouthCount;

    // Pool at most one grazing light per attack team. Keep the two road
    // floods in slots 0 and 1. No shadows or per-body lights on the walls.
    if (!South || Floods.Num()<2) return;
    const int32 Count=FMath::Min(8,AssaultPanels);
    for (int32 I=0;I<Count;++I)
    {
        if (Floods.Num()<=I+2)
        {
            auto* Lamp=NewObject<USpotLightComponent>(this);
            Lamp->SetupAttachment(GetRootComponent());
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetIntensityUnits(ELightUnits::Candelas);
            Lamp->SetIntensity(940.f);
            Lamp->SetLightColor(I%2 ? FLinearColor(1.f,.50f,.20f) : FLinearColor(.32f,.66f,1.f));
            Lamp->SetAttenuationRadius(1140.f);
            Lamp->SetInnerConeAngle(17.f);
            Lamp->SetOuterConeAngle(38.f);
            Lamp->SetCastShadows(false);
            Lamp->SetVisibility(false);
            Lamp->RegisterComponent();
            Floods.Add(Lamp);
        }
        const FWall& Wall=Walls[I];
        const FVector Tangent=FVector::CrossProduct(Wall.Inward,FVector::UpVector);
        const FVector Source=Wall.Foot-Wall.Inward*345.+Tangent*248.+FVector(0,0,Wall.Lip+96);
        Floods[I+2]->SetWorldLocationAndRotation(Source,
            (Wall.Foot+FVector(0,0,Wall.Lip*.49)-Source).Rotation());
    }
}

void ANightWatch::Approach(ACityInfected& E,int32 Panel)
{
    using Route=ACityInfected::ERoute;
    E.Route=Route::Gate;
    if (Walls.IsValidIndex(Panel))
    {
        const FWall& Wall=Walls[Panel];
        E.Foot=Wall.Foot;
        E.Landing=Wall.Landing;
        E.Inward=Wall.Inward;
        E.Lip=Wall.Lip;
        E.Route=Route::Approach;
    }
    E.Enter(ACityInfected::EMode::Pursue,0);
}

void ANightWatch::FollowIntoFarm(ACityInfected& E)
{
    if (!South || !North) return;
    if (Walls.IsEmpty()) SurveyWalls();
    const FVector P=E.GetActorLocation();
    E.bNorth=FVector::DistSquared2D(P,North->GetActorLocation())<FVector::DistSquared2D(P,Gate);
    const auto* Door=GetFarmGate(E.bNorth);
    double Best=FVector::Dist2D(P,Door->GetActorLocation())-(Door->CanPass()?850.:0.);
    int32 Chosen=INDEX_NONE;
    if (E.Kind<2)
        for (int32 I=0;I<Walls.Num();++I)
        {
            const FWall& Wall=Walls[I];
            const double Distance=FVector::Dist2D(P,Wall.Foot);
            if (Distance<Best && FVector::DotProduct(P-Wall.Foot,Wall.Inward)<0.)
            {
                Chosen=I;
                Best=Distance;
            }
        }
    Approach(E,Chosen);
}

void ACityInfected::FallFromWall(float Dt)
{
    if (Route!=ERoute::Drop) return;
    const FVector Here=GetActorLocation();
    const double Z=FMath::Max(Landing.Z,Here.Z-AirSpeed*Dt-490.*Dt*Dt);
    AirSpeed+=980*Dt;
    const FVector To=FMath::VInterpConstantTo(Here,FVector(Landing.X,Landing.Y,Here.Z),Dt,480);
    SetActorLocation(FVector(To.X,To.Y,Z));
    if (Z<=Landing.Z) { Route=ERoute::Inside; AirSpeed=0; }
}

bool ACityInfected::TryVault(FVector Heading)
{
    // Stand() samples the street plane. Never snap a pursuer on a stair or
    // upstairs landing down to the pavement beneath it.
    if (FMath::Abs(GetActorLocation().Z)>28. || !ANightWatch::Find(GetWorld())) return false;
    Foot=GetActorLocation();
    Landing=Foot+Heading*205.;
    const FVector Up(0,0,108);
    const float Scale=GetActorScale3D().X;
    if (!Breach::Stand(GetWorld(),Landing) || !Breach::Clear(GetWorld(),Foot,Foot+Up,Scale) ||
        !Breach::Clear(GetWorld(),Foot+Up,Landing+Up,Scale) || !Breach::Clear(GetWorld(),Landing+Up,Landing,Scale)) return false;
    bStreetVault=Route==ERoute::Street;
    Route=ERoute::Vault;
    Progress=0;
    SetActorRotation(Heading.Rotation());
    return true;
}

bool ANightWatch::Traverse(ACityInfected& E,float Dt)
{
    using Route=ACityInfected::ERoute;
    if (E.Route==Route::Vault)
    {
        E.Progress=FMath::Min(1.f,E.Progress+Dt/.91f);
        const float T=E.Progress;
        E.SetActorLocation(FMath::Lerp(E.Foot,E.Landing,FMath::SmoothStep(.25f,.75f,T))+
            FVector(0,0,108*FMath::Min(1.f,4*FMath::Min(T,1.f-T))));
        if (T>=1) E.Route=E.bStreetVault ? Route::Street : Route::Inside;
        return true;
    }
    if (E.Route==Route::Drop)
    {
        E.FallFromWall(Dt);
        if (!E.IsDead() && E.Route==Route::Inside && FVector::DistSquared2D(E.Landing,E.Foot)<100.)
            E.Route=Route::Gate;
        return true;
    }
    if (E.Route==Route::Crest)
    {
        E.Progress=FMath::Min(1.f,E.Progress+Dt/.68f);
        const FVector Across=FMath::Lerp(E.Foot,E.Landing,FMath::SmoothStep(0.f,1.f,E.Progress));
        E.SetActorLocation(FVector(Across.X,Across.Y,E.Lip+32*FMath::Sin(UE_PI*E.Progress)));
        if (E.Progress>=1) E.Route=Route::Drop;
        return true;
    }
    if (E.Route!=Route::Brace && E.Route!=Route::Climb) return false;
    const bool Walker=E.Kind==0;
    if (Walker)
    {
        int32 Support=0;
        bool Busy=false;
        auto Count=[&](const ACityInfected* Other)
        {
            if (!IsValid(Other) || Other==&E || Other->IsDead() || Other->Kind!=0 ||
                Other->Foot!=E.Foot) return;
            if (Other->Route==Route::Brace && FVector::DistSquared2D(Other->GetActorLocation(),E.Foot)<210.*210.) ++Support;
            if (Other->Route==Route::Climb) Busy=true;
        };
        const FIntPoint Cell(FMath::FloorToInt32(E.Foot.X/112.),FMath::FloorToInt32(E.Foot.Y/112.));
        for (int32 X=-2;X<=2;++X)
            for (int32 Y=-2;Y<=2;++Y)
            {
                const int32* First=CellHeads.Find(Cell+FIntPoint(X,Y));
                for (int32 J=First?*First:INDEX_NONE;J!=INDEX_NONE;J=Horde[J]->NextInCell)
                    Count(Horde[J]);
            }
        if (auto* C=ACityInfectedDirector::Find(GetWorld()))
            for (const ACityInfected* Other:C->Residents) Count(Other);
        if (Support<3 || Busy)
        {
            if (E.Route==Route::Climb)
            {
                E.Landing=E.Foot;
                E.Route=Route::Drop;
            }
            else if ((E.Stall+=Dt)>6.f && !Busy) E.Route=Route::Gate;
            return true;
        }
    }
    if (E.Route==Route::Brace)
    {
        if (!Breach::Stand(GetWorld(),E.Landing) || !Breach::Clear(GetWorld(),E.GetActorLocation(),E.Foot))
        {
            E.Route=Route::Gate;
            return true;
        }
        E.Route=Route::Climb;
        E.Progress=0;
        E.Goal=E.GetActorLocation();
        E.SetActorRotation(E.Inward.Rotation());
    }
    const float ClimbSeconds=FMath::Max(Walker?3.2f:1.75f,E.Lip/(Walker?345.f:530.f));
    E.Progress=FMath::Min(1.f,E.Progress+Dt/ClimbSeconds);
    FVector P=FMath::Lerp(E.Goal,E.Foot,FMath::SmoothStep(0.f,.3f,E.Progress));
    P.Z=FMath::Lerp(E.Foot.Z,double(E.Lip),double(E.Progress));
    E.SetActorLocation(P);
    if (E.Progress>=1)
    {
        const FVector Over(E.Landing.X,E.Landing.Y,E.Lip);
        if (!Breach::Stand(GetWorld(),E.Landing) || !Breach::Clear(GetWorld(),Over,E.Landing))
        {
            E.Landing=E.Foot;
            E.Route=Route::Drop;
        }
        else E.Route=Route::Crest;
        E.Progress=0;
    }
    return true;
}

FVector ANightWatch::Separation(const ACityInfected& E) const
{
    const FVector P=E.GetActorLocation();
    const FIntPoint Cell(FMath::FloorToInt32(P.X/112.),FMath::FloorToInt32(P.Y/112.));
    FVector Push=FVector::ZeroVector;
    for (int32 X=-1;X<=1;++X)
        for (int32 Y=-1;Y<=1;++Y)
        {
            const int32* First=CellHeads.Find(Cell+FIntPoint(X,Y));
            for (int32 J=First?*First:INDEX_NONE;J!=INDEX_NONE;J=Horde[J]->NextInCell)
            {
                const auto* Other=Horde[J].Get();
                if (Other==&E || Other->IsDead()) continue;
                const FVector Diff=P-Other->GetActorLocation();
                const double D=Diff.Size();
                if (D<93.) Push+=Diff.GetSafeNormal2D()*((93.-D)/35.);
            }
        }
    if (!E.bRaider)
        if (auto* C=ACityInfectedDirector::Find(GetWorld())) Push+=C->Separation(E);
    return Push;
}

FVector ANightWatch::Course(ACityInfected& E,FVector Destination,float Dt)
{
    // One leader per origin/destination cell asks Recast for the next turn.
    // Followers reuse the turn, but still sweep every individual movement.
    const FVector From=E.GetActorLocation();
    if ((E.Repath-=Dt)>0 && FVector::DistSquared2D(E.Waypoint,From)>65.*65.) return E.Waypoint;
    E.Repath=.46f;
    Destination.Z=From.Z;
    E.Waypoint=Destination;
    const auto Key=[](FVector V){return FMath::FloorToInt32(V.X/310.)*256+FMath::FloorToInt32(V.Y/310.);};
    const FIntVector Id(Key(From),Key(Destination),E.Kind==3?1:0);
    const double Now=GetWorld()->GetTimeSeconds();
    if (const auto* Shared=Paths.Find(Id); Shared && Shared->Expires>Now &&
        FVector::DistSquared2D(From,Shared->Corner)>90.*90.) return E.Waypoint=Shared->Corner;
    if (Breach::Clear(GetWorld(),From,Destination,E.Kind==3?1.28f:1.f)) return Destination;
    if (PathBudget<=0) { E.Repath=.12f; return Destination; }
    --PathBudget;
    if (auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
    {
        FNavLocation Start,End;
        const FVector Extent(190,190,115);
        if (Nav->ProjectPointToNavigation(From,Start,Extent) && Nav->ProjectPointToNavigation(Destination,End,Extent))
        {
            auto* Path=UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),Start.Location,End.Location);
            if (Path && Path->IsValid() && !Path->IsPartial())
                for (const FVector& Corner:Path->PathPoints)
                    if (FVector::DistSquared2D(Corner,From)>75.*75.)
                    {
                        E.Waypoint=Corner;
                        break;
                    }
        }
    }
    // Outside the baked navmesh, route around obstacles along the actual
    // perimeter. Keep the steering local when a vehicle changes the corridor.
    if (E.Waypoint==Destination)
    {
        const FVector Delta=(Destination-From).GetSafeNormal2D();
        for (double Angle:{35.,-35.,65.,-65.,89.,-89.})
        {
            const FVector Side=From+Delta.RotateAngleAxis(Angle*E.Steering,FVector::UpVector)*315.;
            if (Breach::Clear(GetWorld(),From,Side)) { E.Waypoint=Side; break; }
        }
    }
    Paths.Add(Id,FCourse{E.Waypoint,Now+.72});
    return E.Waypoint;
}

void ANightWatch::Advance(ACityInfected& E,FVector Aim,float Dt,bool bRoute)
{
    const FVector Here=E.GetActorLocation();
    const FVector To=bRoute ? Course(E,Aim,Dt) : Aim;
    const double Spread=E.Route==ACityInfected::ERoute::Gate ? .84 : .52;
    const FVector Dir=((To-Here).GetSafeNormal2D()+Separation(E)*Spread).GetClampedToMaxSize2D(1.);
    E.Mode=ACityInfected::EMode::Pursue;
    const float Pace=(E.Kind==1?(E.bRaider && !bRoute?238.f:395.f):E.Kind==3?154.f:bRoute?184.f:134.f)*E.MarchRate;
    if (Dir.SizeSquared2D()>.015 && E.MoveAlong(Dir,Pace*Dt,Dir.Rotation()))
    {
        E.Speed=Pace*Dir.Size2D();
        E.Stride+=E.Speed*Dt*.042f;
    }
    else E.Repath=0;
    if (E.Route==ACityInfected::ERoute::Gate)
    {
        const bool Progress=FVector::Dist2D(E.GetActorLocation(),Aim)<FVector::Dist2D(Here,Aim)-Dt*15.f;
        E.Stall=FMath::Clamp(E.Stall+(Progress?-.3f:1.f)*Dt,0.f,1.f);
    }
}

AActor* ANightWatch::PickFacility(ACityInfected& E)
{
    if (Facilities.IsEmpty())
    {
        for (TActorIterator<APlantBed> It(GetWorld());It;++It) Facilities.Add(*It);
        for (TActorIterator<AHandPump> It(GetWorld());It;++It) Facilities.Add(*It);
    }
    auto* Health=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
    const FVector P=E.GetActorLocation();
    AActor* Pick=nullptr;
    double Best=DBL_MAX;
    for (auto Weak:Facilities)
    {
        AActor* A=Weak.Get();
        if (!A || Health->GetDurability(A)<=0) continue;
        auto& Assigned=Positions.FindOrAdd(Weak);
        Assigned.RemoveAllSwap([A](const TWeakObjectPtr<ACityInfected>& R){
            return !R.IsValid() || R->IsDead() || R->Facility.Get()!=A;
        });
        if (Assigned.Num()>=3 && !Assigned.Contains(&E)) continue;
        const auto* Bed=Cast<APlantBed>(A);
        double Score=FVector::Dist2D(P,Breach::Edge(A,P))+(Bed ? (Bed->CurrentPlant ? 0. : 60000.) : 30000.);
        if (Score<Best) { Best=Score; Pick=A; }
    }
    if (Pick) Positions.FindOrAdd(Pick).AddUnique(&E);
    return Pick;
}

void ANightWatch::StepBreach(ACityInfected& E,float Dt,AFarmPlayerController* PC)
{
    using Route=ACityInfected::ERoute;
    using Mode=ACityInfected::EMode;
    using Strike=ACityInfected::EStrike;
    E.Speed=0;
    if (Traverse(E,Dt)) return;
    if (E.Mode==Mode::Recover && E.Timer>0) return;
    const FVector Here=E.GetActorLocation();
    AFarmGate* Door=GetFarmGate(E.bNorth);
    const FVector Center=Door ? Door->GetActorLocation() : Gate;
    const int32 Out=E.bNorth ? 1 : Sign;
    const double Outside=Out*(Here.X-Center.X);
    const double Offset=Here.Y-Center.Y;
    const bool Open=Door ? Door->CanPass() : Integrity<=0;
    const bool Spitter=E.Kind==2;
    const bool Heavy=E.Kind==3;
    const float Damage=Heavy?8.f:E.Kind==1?2.f:3.f;
    if (E.Route==Route::Gate && Outside<-95 && FMath::Abs(Offset)<392)
    {
        E.Route=Route::Inside;
        E.Repath=0;
    }
    FVector P=FVector::ZeroVector;
    bool InReach=false;
    const bool SeePlayer=PC->Exploring() && !PC->IsIncapacitated() && !(PC->Terminal && PC->Terminal->Modal()) &&
        E.TrackTarget(PC,E.Route==Route::Inside || !E.bRaider ? 2750. : 215.,P,InReach);
    const bool CanHit=SeePlayer && InReach;
    E.UpdateVoice(SeePlayer);
    const bool AtGate=Outside>=0 && Outside<=278. && FMath::Abs(Offset)<310.;
    auto CanBreak=[&](AActor* A)
    {
        if (!A || Spitter || E.Route!=Route::Inside) return false;
        FVector Edge=Breach::Edge(A,Here);
        if (FVector::DistSquared2D(Edge,Here)>175.*175.) return false;
        FCollisionQueryParams Sight(SCENE_QUERY_STAT(RaidReach),false,&E);
        Sight.AddIgnoredActor(A);
        return !GetWorld()->LineTraceTestByChannel(Here+FVector(0,0,124),Edge+FVector(0,0,57),ECC_Pawn,Sight);
    };
    if (E.Mode==Mode::Windup)
    {
        if (E.Timer>0) return;
        if (E.Victim==Strike::Player && CanHit) E.Strike(PC);
        if (E.Victim==Strike::Gate && AtGate && !Open && !Spitter)
        {
            ++E.AttackCount;
            if (Door) Door->Strike(Damage);
            else Integrity=FMath::Max(0.f,Integrity-Damage);
        }
        if (E.Victim==Strike::Facility && CanBreak(E.Facility.Get()))
        {
            auto* Target=E.Facility.Get();
            auto* Health=GetWorld()->GetSubsystem<UFarmDisasterSubsystem>();
            if (Health->ApplyRaidDamage(Target,Damage))
            {
                ++E.AttackCount;
                if (GetWorld()->GetTimeSeconds()>=NextReport)
                {
                    const auto* Bed=Cast<APlantBed>(Target);
                    const FString Label=Bed ? FString::Printf(TEXT("Field %02d"),Bed->BedID+1) : TEXT("Well");
                    const FVector Position=Target->GetActorLocation();
                    Alert=FString::Printf(TEXT("BREACH    /    %s%s  %s    /    %d%% durability"),
                        Position.X<-2000?TEXT("S"):TEXT("N"),Position.Y>0?TEXT("E"):TEXT("W"),
                        *Label,FMath::CeilToInt(Health->GetDurability(Target)));
                    NextReport=GetWorld()->GetTimeSeconds()+2.5;
                    // The watch banner also carries the gate status. Leave lower-screen feedback free for player actions.
                }
            }
        }
        E.Enter(Mode::Recover,Heavy?2.2f:Spitter?2.8f:E.Kind==1?1.45f:1.7f);
        return;
    }
    auto Windup=[&](Strike Type,FVector Point)
    {
        E.Victim=Type;
        E.LockedAim=Point;
        E.SetActorRotation((Point-Here).GetSafeNormal2D().Rotation());
        E.Enter(Mode::Windup,Heavy?1.25f:Spitter?.95f:E.Kind==1?.43f:.7f);
    };
    if (CanHit) { Windup(Strike::Player,P); return; }
    if (E.Route==Route::Approach)
    {
        if (FVector::Dist2D(E.Foot,Here)<(E.Kind==0?175.:75.))
        {
            E.Route=Route::Brace;
            E.Stall=0;
            E.SetActorRotation(E.Inward.Rotation());
        }
        else Advance(E,E.Foot,Dt,!E.bRaider);
        return;
    }
    if (E.Route==Route::Gate)
    {
        if (!Open && AtGate)
        {
            if (!Spitter) Windup(Strike::Gate,Center+FVector(0,Offset,0));
            return;
        }
        FVector Aim=Center;
        if (FMath::Abs(Offset)>500.)
        {
            // Go around the outside corners, never cut across the perimeter.
            if (Outside<770.)
                Aim=FVector(Center.X+Out*1000.,FMath::Sign(Here.Y)*FMath::Max(4600.,FMath::Abs(Here.Y)),0);
            else Aim+=FVector(Out*965,FMath::Clamp(Offset,-345.,345.),0);
        }
        else if (Open) Aim+=FVector(-Out*510,E.GateOffset*FMath::Clamp((Door?Door->GetOpenFraction():1.f)-.22f,0.f,.75f),0);
        else Aim+=FVector(Out*126,E.GateOffset,0);
        Advance(E,Aim,Dt,!E.bRaider || E.Stall>.3f || FMath::Abs(Offset)>500. || (Open && Outside<280.));
        return;
    }
    if (SeePlayer)
    {
        E.Facility.Reset();
        E.Seek=0;
        Advance(E,P+(Here-P).GetSafeNormal2D()*105.,Dt,true);
        return;
    }
    if (!Spitter && (E.Seek-=Dt)<=0.f)
    {
        E.Facility=PickFacility(E);
        E.Seek=1.5f+.5f*E.MarchRate;
    }
    if (auto* Target=E.Facility.Get())
    {
        const FVector Edge=Breach::Edge(Target,Here);
        if (CanBreak(Target)) Windup(Strike::Facility,Target->GetActorLocation());
        else Advance(E,Edge+(Here-Edge).GetSafeNormal2D()*82.,Dt,true);
    }
    else
    {
        // Unassigned attackers spread out along the service lane, instead of
        // stacking on the single point at the gate or tracking through walls.
        const FVector Patrol(-2200+1650*FMath::Sin(E.Stride*.01f+E.Home.Y),E.GateOffset*1.6f,0);
        if (FVector::DistSquared2D(Patrol,Here)>155.*155.) Advance(E,Patrol,Dt,true);
    }
}
