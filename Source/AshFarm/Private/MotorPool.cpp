#include "GreylineRover.h"
#include "AshFarmFoley.h"
#include "StreetFleet.h"
#include "StreetAftermath.h"

#include "Camera/CameraTypes.h"
#include "CityInfected.h"
#include "CitySiege.h"
#include "TowerSerpent.h"
#include "CityStreets.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FarmGlazing.h"
#include "GameFramework/Character.h"
#include "GameFramework/HUD.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

FName AGreylineRover::GetVehicleType() const
{
    if (Street) return FName(Street->Type);
    switch (Kind)
    {
        case EGreylineDrive::Bike: return TEXT("Bike");
        case EGreylineDrive::Tank: return TEXT("Tank");
        case EGreylineDrive::VTOL: return TEXT("VTOL");
        default: return TEXT("Truck");
    }
}

const TCHAR* AGreylineRover::Callsign() const
{
    if (Street) return Street->Label;
    switch (Kind)
    {
        case EGreylineDrive::Bike: return TEXT("Kestrel bike");
        case EGreylineDrive::Tank: return TEXT("Mastiff tank");
        case EGreylineDrive::VTOL: return TEXT("Osprey VTOL");
        default: return TEXT("Truck 06");
    }
}

AGreylineRover* AGreylineRover::Nearby(const ACharacter* Visitor)
{
    if (!IsValid(Visitor)) return nullptr;
    AGreylineRover* Best=nullptr;
    double Dist=MAX_dbl;
    // Query the nearby collision hulls. A bus door may be more than four
    // metres from its centre, and the other districts need no per-frame scan.
    TArray<FOverlapResult> Hits;
    const FVector P=Visitor->GetActorLocation();
    Visitor->GetWorld()->OverlapMultiByObjectType(Hits,P,FQuat::Identity,
        FCollisionObjectQueryParams(ECC_WorldDynamic),FCollisionShape::MakeSphere(320.f),
        FCollisionQueryParams(SCENE_QUERY_STAT(VehicleDoors),false,Visitor));
    for (const auto& Hit:Hits)
    {
        auto* Vehicle=Cast<AGreylineRover>(Hit.GetActor());
        if (!Vehicle) continue;
        const FTransform& Pose=Vehicle->GetActorTransform();
        const FVector Door=Vehicle->Street ? Pose.TransformPosition(
            FVector(Vehicle->Street->DoorX(Pose.InverseTransformPosition(P).X),0,0)) : Vehicle->GetActorLocation();
        const double D=FVector::DistSquared2D(Door,P);
        if (D<Dist && Vehicle->CanBoard(Visitor)) { Best=Vehicle; Dist=D; }
    }
    return Best;
}

void AGreylineRover::InstallMotorPool()
{
    // Stage on opposite shoulders of the south cross street. Try alternate
    // bays if the active layout, an obstacle or an overhead span blocks one.
    for (auto Model : {EGreylineDrive::Tank, EGreylineDrive::VTOL})
    {
        const bool VTOL=Model==EGreylineDrive::VTOL;
        bool Parked=false;
        for (double East : {1930.,2900.,1250.,3620.})
        {
            // Leave the centre of the cross street clear for a 2.44 m bus.
            // The VTOL's fans extend 2.60 m on either side of the fuselage.
            const double Offset=VTOL ? 435. : 335.;
            for (double North : {-10000.-Offset,-10000.+Offset,-14000.-Offset,-18000.-Offset})
            {
                const FVector Bay(North,VTOL?East:-East,0);
                if (VTOL && GetWorld()->SweepTestByChannel(Bay+FVector(0,0,180),Bay+FVector(0,0,6500),
                    FQuat::Identity,ECC_Pawn,FCollisionShape::MakeBox(FVector(265,286,95)))) continue;
                if (SpawnAt(GetWorld(),Model,Bay,VTOL?90.f:-90.f)) { Parked=true; break; }
            }
            if (Parked) break;
        }
        if (!Parked) UE_LOG(LogTemp,Warning,TEXT("Motor pool has no clear %s bay"),VTOL?TEXT("VTOL"):TEXT("tank"));
    }
    InstallStreetFleet();
    StreetAftermath::Install(GetWorld());
    BikeDraw.GenerateNewSeed();
    for (int I=0;I<3;++I) RefreshBikes();
    GetWorldTimerManager().SetTimer(BikeClock,this,&AGreylineRover::RefreshBikes,5.f,true);
}

void AGreylineRover::RefreshBikes()
{
    // The original truck owns the one streaming timer. Never move a bike
    // that the player used. Only unseen, untouched stock can be recycled.
    auto* Visitor=UGameplayStatics::GetPlayerPawn(this,0);
    const FVector P=Visitor?Visitor->GetActorLocation():FVector::ZeroVector;
    AGreylineRover* Far=nullptr;
    double FarDist=FMath::Square(56000.);
    int32 Bikes=0, Local=0;
    for (TActorIterator<AGreylineRover> It(GetWorld()); It; ++It)
    {
        if (It->Kind!=EGreylineDrive::Bike) continue;
        ++Bikes;
        const double D=FVector::DistSquared2D(It->GetActorLocation(),P);
        if (D<FMath::Square(23000.)) ++Local;
        if (!It->bUsed && D>FarDist && !It->WasRecentlyRendered(2.f)) { FarDist=D; Far=*It; }
    }
    if (Local>=3 || (Bikes>=12 && !Far)) return;

    // Sample actual lane segments including residential bends. Spawn far
    // enough away that arrivals cannot block an oncoming player.
    for (int Trial=0;Trial<30;++Trial)
    {
        const FVector Probe=P+FRotator(0,BikeDraw.FRandRange(-180.f,180.f),0).Vector()*BikeDraw.FRandRange(9800.f,19000.f);
        FVector Candidate, Tangent;
        double Cost=FMath::Square(3500.);
        bool Found=false;
        InfectedStreets::VisitNearby(Probe,3500.,[&](const InfectedStreets::FSegment& Road)
        {
            const FVector Offset(Road.DX,Road.DY,0);
            const FVector Mid=FVector(Road.North,Road.East,0)+Offset*.5;
            const double D=FVector::DistSquared2D(Mid,Probe);
            if (D>=Cost || InfectedStreets::Protected(Mid)) return false;
            Tangent=Offset.GetSafeNormal();
            Candidate=Mid+FVector(-Tangent.Y,Tangent.X,0)*(Road.Radius-77.);
            Cost=D;
            Found=true;
            return false;
        });
        if (!Found || FVector::DistSquared2D(Candidate,P)<FMath::Square(9000.)) continue;
        bool Clear=true;
        for (TActorIterator<AGreylineRover> It(GetWorld()); It; ++It)
            if (FVector::DistSquared2D(It->GetActorLocation(),Candidate)<FMath::Square(3700.)) { Clear=false; break; }
        if (Clear && SpawnAt(GetWorld(),EGreylineDrive::Bike,Candidate,Tangent.Rotation().Yaw))
        {
            if (Bikes>=12 && Far) Far->Destroy();
            return;
        }
    }
}

void AGreylineRover::SetFlightAndFire(float Vertical,bool bShoot)
{
    Climb=Aircraft() && Occupied() ? FMath::Clamp(Vertical,-1.f,1.f) : 0.f;
    bTrigger=Armed() && Occupied() && bShoot;
}

void AGreylineRover::AirStep(float Dt,float Throttle,float Turn,bool bBrake)
{
    const FVector Here=GetActorLocation();
    const float TargetSpeed=Throttle*(Throttle>=0.f?MaxForwardSpeed():1600.f);
    Speed=FMath::FInterpConstantTo(Speed,bBrake?0.f:TargetSpeed,Dt,bBrake?6200.f:bBoosting?4800.f:2400.f);
    LiftSpeed=FMath::FInterpConstantTo(LiftSpeed,Climb*1740.f,Dt,4000.f);
    const FRotator Heading(0,GetActorRotation().Yaw+Turn*Dt*64.f,0);
    FCollisionQueryParams Path(SCENE_QUERY_STAT(OspreyFlight),false,this);
    Path.AddIgnoredActor(Driver.Get());
    const FCollisionShape Shell=FCollisionShape::MakeBox(Hull->GetUnscaledBoxExtent());
    auto Clear=[&](FVector Start,FVector End)
    {
        const FVector Up(0,0,119);
        return !GetWorld()->SweepTestByChannel(Start+Up,End+Up,Heading.Quaternion(),ECC_Pawn,Shell,Path)
            && !GetWorld()->OverlapBlockingTestByChannel(End+Up,Heading.Quaternion(),ECC_Pawn,Shell,Path);
    };
    if (bLanded && Climb<=0.f)
    {
        // The pad lock stays engaged until the pilot commands lift.
        Speed=LiftSpeed=0;
        return;
    }
    FVector Next=Here+Heading.Vector()*(Speed*Dt);
    if (!Clear(Here,Next))
    {
        MetalImpact(FMath::Abs(Speed));
        Speed=0;
        Next=Here;
    }
    if (!Clear(Here,Here)) return;
    // Keep inside the playable region and bounded even above the map edge.
    FHitResult Floor;
    const FVector Top=Next+FVector(0,0,25);
    if (!GetWorld()->LineTraceSingleByChannel(Floor,Top,Top-FVector(0,0,120000),ECC_Pawn,Path))
    {
        Speed=0.f;
        Next=Here;
        if (!GetWorld()->LineTraceSingleByChannel(Floor,Here+FVector(0,0,25),Here-FVector(0,0,120000),ECC_Pawn,Path)) return;
    }
    const double Z=Floor.ImpactPoint.Z;
    FVector Lift=Next;
    Lift.Z+=LiftSpeed*Dt;
    if (Lift.Z>41000 && LiftSpeed>0) { Lift.Z=Next.Z; LiftSpeed=0; }
    if (Lift.Z<=Z+12 && LiftSpeed<=0)
    {
        Lift.Z=Z;
        FRotator Touch=Heading;
        if (FMath::Abs(Speed)<28 && Floor.ImpactNormal.Z>.987 && !Cast<AGreylineRover>(Floor.GetActor())
            && FitTerrain(Lift,Touch,true) && FMath::Abs(Lift.Z-Z)<12 && Touch.RotateVector(FVector::UpVector).Z>.987)
        {
            bLanded=true;
            Speed=LiftSpeed=Clearance=0;
            SetActorLocationAndRotation(Lift,Touch);
            return;
        }
        // A rejected descent onto an occupied or obstructed pad is a hull
        // strike. The successful landing and altitude limiter above are quiet.
        MetalImpact(-LiftSpeed);
        Lift.Z=FMath::Max(Next.Z,Z+12.);
        LiftSpeed=0;
    }
    if (Clear(Next,Lift)) Next=Lift;
    else
    {
        MetalImpact(FMath::Abs(LiftSpeed));
        LiftSpeed=0;
    }
    Clearance=float(FMath::Max(0.,Next.Z-Z));
    bLanded=false;
    SetActorLocationAndRotation(Next,Heading);
}

void AGreylineRover::WeaponFX(float Dt)
{
    Cooldown=FMath::Max(0.f,Cooldown-Dt);
    Confirmation=FMath::Max(0.f,Confirmation-Dt);
    if (Flash>0 && (Flash-=Dt)<=0)
    {
        Trail->SetHiddenInGame(true);
        Blast->SetHiddenInGame(true);
    }
    if (Barrel)
    {
        const float Return = FMath::Max(0.f,Flash)/(Aircraft() ? .07f : .14f);
        Barrel->SetRelativeLocation(Barrel->GetRelativeRotation().Vector() *
            ((Aircraft() ? -3. : -14.)*Return*Return));
    }
    if (Aircraft())
    {
        Spin[0]=FMath::Fmod(Spin[0]+Dt*(bLanded?210:1700),360.f);
        for (int I=0;I<2;++I) Wheels[I]->SetRelativeRotation(FRotator(0,I?Spin[0]:-Spin[0],0));
    }
}

void AGreylineRover::UpdateTurret(float Dt)
{
    FMinimalViewInfo Camera;
    CalcCamera(Dt,Camera);
    const bool Air=Aircraft();
    const FVector Pivot=Turret->GetComponentLocation();
    const FVector Aim=Camera.Rotation.Vector();
    const FVector Far=Camera.Location+Aim*(Air?49000.:34000.);
    FCollisionQueryParams Line(SCENE_QUERY_STAT(VehicleGun),false,this);
    Line.AddIgnoredActor(Driver.Get());
    FHitResult Hit;
    GetWorld()->LineTraceSingleByChannel(Hit,Camera.Location,Far,ECC_Visibility,Line);
    auto* Windows=GetWorld()->GetSubsystem<UFarmWindowSystem>();
    if (bTrigger && Cooldown<=0.f && Windows) Windows->Intercept(Camera.Location,Far,Hit,true);
    Sighted=Hit.bBlockingHit?Hit.GetActor():nullptr;
    const FVector Target=Hit.bBlockingHit?Hit.ImpactPoint:Far;
    const FRotator Desired=(Target-Pivot).Rotation();
    Turret->SetWorldRotation(FRotator(0,Desired.Yaw,0));
    Barrel->SetRelativeRotation(FRotator(Desired.Pitch,0,0));
    if (!bTrigger || Cooldown>0.f || FVector::DotProduct(Aim,Desired.Vector())<.18) return;

    // Check cover at the pivot, even if a long barrel protrudes past a wall.
    const FVector Direction=Desired.Vector();
    const FVector TraceEnd=Target+Direction*5.;
    GetWorld()->LineTraceSingleByChannel(Hit,Pivot,TraceEnd,ECC_Visibility,Line);
    if (Windows) Windows->Intercept(Pivot,TraceEnd,Hit);
    const bool Contact=Hit.bBlockingHit;
    const FVector End=Contact?Hit.ImpactPoint:Target;
    const FVector Start=Pivot+Direction*FMath::Min(Air?91.:323.,FVector::Distance(End,Pivot)*.9);
    const FVector Ray=End-Start;
    ++Shots;
    Cooldown=Air?.133f:1.55f;
    Flash=Air?.07f:.14f;
    Trail->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Direction).ToQuat(),(Start+End)*.5,
        FVector(Air?.034:.085,Air?.034:.085,Ray.Size()*.01)));
    Trail->SetHiddenInGame(false);
    Blast->SetWorldLocation(End);
    Blast->SetWorldScale3D(FVector(Air?.64:2.55));
    Blast->SetHiddenInGame(!Contact);
    UAshFarmFoley::Play(this, Air ? TEXT("VtolFire") : TEXT("TankFire"), Air ? .57f : .82f);
    if (!Contact) return;

    auto Strike=[&](AActor* Other,float Power)
    {
        if (!IsValid(Other)) return false;
        if (auto* Titan=Cast<ACityTitan>(Other)) return Titan->ApplyCombatHit(Power,Driver.Get());
        if (auto* Viper=Cast<ATowerSerpent>(Other)) return Viper->ApplyCombatHit(Power,Driver.Get());
        if (auto* Enemy=Cast<ACityInfected>(Other)) return Enemy->ApplySupportHit(Power,GetActorLocation());
        return false;
    };
    AActor* Direct=Hit.GetActor();
    bool Scored=Strike(Direct,Air?70.f:365.f);
    if (!Air)
    {
        const FVector Centre=End+Hit.ImpactNormal*5.;
        TArray<FOverlapResult> Neighbours;
        GetWorld()->OverlapMultiByChannel(Neighbours,Centre,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(565.f),Line);
        TSet<AActor*> Checked;
        Checked.Add(Direct);
        for (const auto& Result:Neighbours)
        {
            AActor* Other=Result.GetActor();
            if (!IsValid(Other) || Checked.Contains(Other)) continue;
            const bool Serpent=Other->IsA<ATowerSerpent>();
            if (!Other->IsA<ACityInfected>() && !Other->IsA<ACityTitan>() && !Serpent) continue;
            // The serpent's actor origin is inside the tower, far below the actual coils.
            const FVector Probe=Serpent && Result.GetComponent() ? Result.GetComponent()->Bounds.Origin : Other->GetActorLocation();
            FHitResult Cover;
            if (GetWorld()->LineTraceSingleByChannel(Cover,Centre,Probe,ECC_Visibility,Line)
                && Cover.GetActor()!=Other) continue;
            Checked.Add(Other);
            Scored|=Strike(Other,175.f);
        }
    }
    if (Scored) Confirmation=.18f;
}

void AGreylineRover::DrawGuns(AHUD* HUD,float X,float Y) const
{
    if (!Armed()) return;
    const FLinearColor Ink(.03f,.025f,.02f,.81f),Gold(1.f,.5f,.14f),Ice(.52f,.87f,.95f);
    const float S=FMath::Clamp(Y/450.f,.78f,1.8f);
    for (int D : {-1,1})
    {
        HUD->DrawLine(X+D*5*S,Y,X+D*14*S,Y,Ice,2*S);
        HUD->DrawLine(X,Y+D*5*S,X,Y+D*14*S,Ice,2*S);
        if (Confirmation>0) for (int E : {-1,1})
            HUD->DrawLine(X+D*8*S,Y+E*8*S,X+D*15*S,Y+E*15*S,Gold,3*S);
    }
    HUD->DrawRect(Ink,X-31*S,Y+23*S,62*S,5*S);
    HUD->DrawRect(Cooldown>0?Gold:Ice,X-30*S,Y+24*S,60*S*(1.f-Cooldown/(Aircraft()?.133f:1.55f)),3*S);
    const auto* Giant=Cast<ACityTitan>(Sighted.Get());
    const auto* Viper=Cast<ATowerSerpent>(Sighted.Get());
    if ((Giant && !Giant->IsDead()) || (Viper && !Viper->IsRepelled()))
    {
        const float Remaining=Viper ? Viper->GetHealth() : Giant->GetHealth();
        const float MaxHP=Viper ? Viper->GetMaxHealth() : Giant->GetMaxHealth();
        const float HP=Remaining/MaxHP;
        const auto Name=FString::Printf(TEXT("%s    %d / %d"), Viper ? TEXT("SPIRE VIPER") : *Giant->GetVariant().ToString().ToUpper(),
            FMath::CeilToInt(Remaining),FMath::CeilToInt(MaxHP));
        auto* Font=GEngine->GetLargeFont();
        float Width, Height;
        HUD->GetTextSize(Name,Width,Height,Font,.77f*S);
        HUD->DrawRect(Ink,X-109*S,Y-80*S,218*S,27*S);
        HUD->DrawText(Name,Ice,X-Width*.5f,Y-67*S-Height*.5f,Font,.77f*S);
        HUD->DrawRect(Gold,X-109*S,Y-56*S,218*S*HP,3*S);
    }
}
