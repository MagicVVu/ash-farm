#include "StreetFleet.h"

#include "CityStreets.h"
#include "StreetClearance.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "MotorCoachwork.h"

namespace StreetCars
{
    // Centimetres. Wheelbase and track are stored as half spans.
    // The last five values are camera distance, top speed, power, brakes and steering lock.
    static const FStreetVehicleSpec Models[] = {
        {EGreylineDrive::Taxi, TEXT("Taxi"), TEXT("Yellow taxi"), {450,184,165}, 134,79,33,22,
            {17,-40,116}, {226,65,62}, 710,2100,530,1580,36},
        {EGreylineDrive::Police, TEXT("Police"), TEXT("Police car"), {464,184,162}, 134,79,33,22,
            {17,-40,116}, {227,65,62}, 725,2520,705,1950,35},
        {EGreylineDrive::Sedan, TEXT("Sedan"), TEXT("Family car"), {450,184,150}, 134,79,33,22,
            {17,-40,116}, {226,65,62}, 710,2000,490,1490,34},
        {EGreylineDrive::Bus, TEXT("Bus"), TEXT("City bus"), {910,244,307}, 257,100,46,30,
            {338,-67,178}, {456,84,67}, 1280,1360,285,1030,41},
        {EGreylineDrive::Van, TEXT("Van"), TEXT("Panel van"), {480,190,239}, 147,80,35,23,
            {86,-40,147}, {241,68,76}, 845,1750,405,1330,37}
    };

    const FStreetVehicleSpec* Find(EGreylineDrive Kind)
    {
        for (const auto& Model : Models)
            if (Model.Kind==Kind) return &Model;
        return nullptr;
    }

    // Both sides of a wheel share the same mesh. The two rim patterns use
    // identical tyre bounds, with the local axle along Y.
    static UStaticMesh* RoadTyre(bool Heavy)
    {
        using namespace AshMotorArt;
        FCoach S;
        S.Loft(Tread,{{{0,-11,0},24,24},{{0,-10,0},29.5,29.5},{{0,-8,0},32,32},
            {{0,-6,0},33,33},{{0,6,0},33,33},{{0,8,0},32,32},{{0,10,0},29.5,29.5},
            {{0,11,0},24,24},{{0,10,0},20,20},{{0,-10,0},20,20}},
            V::ForwardVector,V::UpVector,32,1.,true);
        S.Rim(Iron,V::ZeroVector,V::RightVector,21,18,20,24);
        S.Rod(Charcoal,{0,-5,0},{0,5,0},18.5,24);
        const int32 Lugs=Heavy?8:5;
        for (int32 Side : {-1,1})
        {
            const V N(0,Side,0);
            S.Rim(Zinc,N*10,N,21.4,18.9,1.6);
            S.Rim(Charcoal,N*10.9,N,25,24.1,.5);
            S.Rod(Iron,N*5,N*10.5,Heavy?12.:8.,16,.89);
            for (int32 I=0; I<Lugs; ++I)
            {
                const double Angle=I*360./Lugs;
                const V Axis=FRotator(Angle,0,0).Vector();
                const V Bolt=Axis*(Heavy?7.7:5.2);
                S.Rod(Zinc,Bolt+N*10,Bolt+N*11.25,.95,6);
                S.Panel(Heavy?int(Iron):int(Zinc),Axis*13.+N*8.2,V(14,3.2,Heavy?6:4),.92,V::ZeroVector,FRotator(Angle,0,0));
            }
            S.Rod(Zinc,N*10.45,N*11.5,Heavy?5.:3.8,12,.9);
        }
        return S.Build();
    }

    static UStaticMesh* Shell(EGreylineDrive Kind,int32 Paint)
    {
        static TMap<int32,TWeakObjectPtr<UStaticMesh>> Meshes;
        const int32 Key=int32(Kind)*3+Paint;
        if (UStaticMesh* Existing=Meshes.FindRef(Key).Get()) return Existing;
        UStaticMesh* Mesh=Kind==EGreylineDrive::Bus || Kind==EGreylineDrive::Van ?
            BuildCommercial(Kind,Paint) : BuildSaloon(Kind,Paint);
        Meshes.Add(Key,Mesh);
        return Mesh;
    }

    // Test a straight stretch ahead, room to reverse, and the door side.
    // A low ray also rules out the top of a wreck or a
    // raised rail deck being mistaken for a patch of asphalt.
    static bool BayClear(UWorld* World,const FStreetVehicleSpec& Car,const FVector& P,const FVector& F)
    {
        const FQuat Q=F.Rotation().Quaternion();
        const FVector Right(-F.Y,F.X,0);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(StreetParking),false);
        const FVector Half=Car.Size*.5;
        using namespace InfectedStreets;
        if (StreetClearance::BlocksCrossing(P, Half.Size2D())) return false;
        // On a tight bend the next chord can turn towards the bonnet or
        // boot. Leave at least a bus half-width (122 cm) along the whole bay.
        const double Buffer=Half.Y+127.;
        if (VisitNearby(P,Half.X+Buffer,[&](const FSegment& Road)
        {
            const FVector Start(Road.North,Road.East,0);
            FVector A,B;
            FMath::SegmentDistToSegmentSafe(P-F*Half.X,P+F*Half.X,
                Start,Start+FVector(Road.DX,Road.DY,0),A,B);
            return FVector::DistSquared2D(A,B)<FMath::Square(Buffer);
        })) return false;

        // A door approach is walkable ground and will pass the physics test.
        // Leave the path from the pavement to the threshold open, including
        // entrances at an angle to the kerb on residential bends.
        const double Reach=Half.Size2D()+400.+90.; // longest approach plus pedestrian clearance
        const int32 Start=int32(Algo::LowerBoundBy(Doors,P.X-Reach,&FDoor::North));
        for (int32 I=Start; I<int32(UE_ARRAY_COUNT(Doors)) && Doors[I].North<=P.X+Reach; ++I)
        {
            const auto& Door=Doors[I];
            if (FMath::Abs(Door.East-P.Y)>Reach) continue;
            const FVector Axis=Door.Inward();
            const double X=FMath::Abs(FVector::DotProduct(Axis,F));
            const double Y=FMath::Abs(FVector::DotProduct(Axis,Right));
            const double Depth=Half.X*X+Half.Y*Y+90.;
            if (Door.Lateral(P)<Half.X*Y+Half.Y*X+90. &&
                Door.Along(P)>-Door.Approach-Depth && Door.Along(P)<Depth) return false;
        }
        const bool Bus=Car.Kind==EGreylineDrive::Bus;
        const FVector Outward=Bus ? Right : -Right;
        const FVector Centre=P+F*245.+Outward*68.+FVector(0,0,Half.Z+12.);
        if (World->OverlapBlockingTestByChannel(Centre,Q,ECC_Pawn,
            FCollisionShape::MakeBox(Half+FVector(380,76,-15)),Query)) return false;
        auto Supported=[&](const FVector& Probe)
        {
            FHitResult Hit;
            const FVector Z(0,0,85);
            return World->LineTraceSingleByChannel(Hit,Probe+Z,Probe-Z,ECC_Pawn,Query) &&
                !Hit.bStartPenetrating && Hit.ImpactNormal.Z>=.97 && FMath::Abs(Hit.ImpactPoint.Z)<=20.;
        };
        const FVector Side=P+Outward*(Half.Y+90.);
        return Supported(P) && Supported(P+F*(Half.X+475.)) && Supported(Side+F*Car.DoorX(Car.Eye.X)) &&
            (!Bus || Supported(Side+F*Car.BusRear));
    }
}

bool AGreylineRover::MakeStreetShell()
{
    using namespace StreetCars;
    const FVector P=GetActorLocation();
    const int32 Paint=Street->PaintAt(P);
    Body->SetStaticMesh(Shell(Kind,Paint));
    // Cull the chassis and wheels together. The denser parking grid should
    // not keep several extra blocks of distant wheel geometry on screen.
    constexpr float FleetRange = PLATFORM_ANDROID ? 6500.f : 18000.f;
    Body->SetCullDistance(FleetRange);
    const bool Heavy=Kind==EGreylineDrive::Bus || Kind==EGreylineDrive::Van;
    static TWeakObjectPtr<UStaticMesh> Rims[2];
    auto& Rim=Rims[int32(Heavy)];
    if (!Rim.IsValid()) Rim=RoadTyre(Heavy);
    const float S=Street->Radius/33.f;
    for (auto& Wheel : Wheels)
    {
        Wheel->SetStaticMesh(Rim.Get());
        Wheel->SetRelativeScale3D(FVector(S,Street->TreadWidth/22.f,S));
        Wheel->SetCullDistance(FleetRange);
    }
    for (int32 I=0;I<2;++I)
        Lamps[I]->SetRelativeLocation(Street->Lamp*FVector(1,I?1:-1,1));
    return Body->GetStaticMesh() && Rim.IsValid();
}

void AGreylineRover::InstallStreetFleet()
{
    using namespace StreetCars;
    using namespace InfectedStreets;
    // Street segments also include short chords along curved residential
    // roads. Keep long buses on avenues and reserve narrower blocks for cars.
    struct FBay
    {
        FVector Mid, Forward;
        double Width;
    };
    TArray<FBay> Bays;
    for (const auto& Road : Segments)
    {
        if (Road.Radius<365) continue;
        const FVector Delta(Road.DX,Road.DY,0);
        const FVector Mid=FVector(Road.North,Road.East,0)+Delta*.5;
        if (Protected(Mid)) continue;
        const FVector F=Delta.GetSafeNormal();
        // Exclude junctions, including the crossing streets on sloping grids.
        if (VisitNearby(Mid,1470.,[&](const FSegment& Other)
        {
            const FVector Tangent(Other.DX,Other.DY,0);
            return FMath::Abs(FVector::DotProduct(Tangent.GetSafeNormal(),F))<.72 &&
                FVector::DistSquared2D(Mid,Other.Project(Mid))<FMath::Square(1470.);
        })) continue;
        Bays.Add({Mid,F,double(Road.Radius)});
    }

    Bays.StableSort([](const FBay& A,const FBay& B){return A.Mid.SizeSquared()<B.Mid.SizeSquared();});
    TArray<FVector> OccupiedBays;
    TSet<FIntPoint> Blocks;
    FRandomStream Kerb(804);
    auto ParkAt = [&](const FBay& Bay,const FStreetVehicleSpec& Car,bool NearFarm)
    {
        // One random bay per 63 m square. Also enforce a gap across cell
        // boundaries so adjacent bends leave space for traffic and bikes.
        constexpr double Cell=6300.;
        const FIntPoint Block(FMath::FloorToInt32(Bay.Mid.X/Cell),FMath::FloorToInt32(Bay.Mid.Y/Cell));
        if (!NearFarm && Blocks.Contains(Block)) return false;
        if (Car.Kind==EGreylineDrive::Bus && Bay.Width<500.) return false;
        const double Spacing=NearFarm?3200.:4200.;
        for (const FVector& Site : OccupiedBays)
            if (FVector::DistSquared2D(Site,Bay.Mid)<FMath::Square(Spacing)) return false;
        // Always parallel park on the right. Flip the heading to try the
        // opposite kerb when a streetlight, shelter or burned car is in the way.
        const double First=NearFarm || Kerb.RandRange(0,1)==0 ? 1. : -1.;
        for (double Side : {First,-First})
        {
            const FVector F=Bay.Forward*Side;
            const FVector P=Bay.Mid+FVector(-F.Y,F.X,0)*(Bay.Width-Car.Size.Y*.5-47.);
            if (Protected(P) || !BayClear(GetWorld(),Car,P,F)) continue;
            if (SpawnAt(GetWorld(),Car.Kind,P,F.Rotation().Yaw))
            {
                OccupiedBays.Add(Bay.Mid);
                Blocks.Add(Block);
                return true;
            }
        }
        return false;
    };
    // Keep one of each model within walking distance of the farm. The
    // remaining bays use the same seed every game, independent of bike draws.
    for (const auto& Car : Models)
    {
        bool Placed=false;
        for (const FBay& Bay : Bays)
            if (ParkAt(Bay,Car,true)) { Placed=true; break; }
        if (!Placed) UE_LOG(LogTemp,Warning,TEXT("No suitable street parking for %s"),Car.Label);
    }
    FRandomStream Draw(423);
    for (int32 I=Bays.Num()-1;I>0;--I) Bays.Swap(I,Draw.RandRange(0,I));
    for (const auto& Bay : Bays)
    {
        const int32 Roll=Draw.RandRange(0,99);
        const EGreylineDrive Choice=Roll<12 && Bay.Width>=500.?EGreylineDrive::Bus:
            Roll<24?EGreylineDrive::Taxi:Roll<35?EGreylineDrive::Police:Roll<58?EGreylineDrive::Van:EGreylineDrive::Sedan;
        ParkAt(Bay,*Find(Choice),false);
    }
    UE_LOG(LogTemp,Display,TEXT("Street fleet parked %d vehicles"),OccupiedBays.Num());
}
