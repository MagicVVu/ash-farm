#include "StreetAftermath.h"
#include "CityStreets.h"
#include "StreetClearance.h"
#include "FieldPanels.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/BoxElem.h"
#include "TimerManager.h"

namespace StreetAftermath
{
    using AshMotorArt::FSheet;
    using V = FVector;
    enum EStone { Concrete, Shale, Brick, Rust, Gravel };

    static UMaterialInterface* Surface(int Index)
    {
        static const TCHAR* Names[] = {TEXT("concrete"), TEXT("shale"), TEXT("kiln"), TEXT("rust"), TEXT("gravel")};
        return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(
            TEXT("/Game/0_/Warehouse/Greyline/Materials/M_%s.M_%s"), Names[Index], Names[Index]));
    }

    // Broken faces with a tapered, sheared crown. The long pieces sit at
    // different angles from the bed of aggregate beneath them.
    static void Fragment(FSheet& S, FRandomStream& R, int Paint, V P, V Extent, FRotator Angle, int Sides)
    {
        V Bottom[12], Top[12];
        const V Base = P - Angle.RotateVector(V(0,0,Extent.Z));
        const V Shift = Angle.RotateVector(V(Extent.X*.08, -Extent.Y*.06, Extent.Z));
        for (int I=0; I<Sides; ++I)
        {
            const double A = (I+.5)*2.*UE_DOUBLE_PI/Sides;
            const double Scale = R.FRandRange(.78f,1.f) * (Sides==4 ? 1.414 : 1.);
            const V Edge = V(Extent.X*FMath::Cos(A), Extent.Y*FMath::Sin(A), 0)*Scale;
            Bottom[I] = Base + Angle.RotateVector(Edge);
            Top[I] = P + Shift + Angle.RotateVector(Edge*R.FRandRange(.58f,.95f)
                + V(0,0,Extent.Z*R.FRandRange(-.4f,.25f)));
        }
        S.Bridge(Paint,Bottom,Top,Sides,Base,P+Shift);
    }

    static UStaticMesh* BuildPile(int Variant)
    {
        FRandomStream R(7807 + 73*Variant);
        FSheet S;
        const bool Wall = Variant==1;
        const double Height = Wall ? 48. : Variant==2 ? 24. : 37.;
        // A low skirt of road grit with separate spill at both ends.
        Fragment(S,R,Gravel,{0,0,2},{158,76,6},{},12);
        Fragment(S,R,Shale,{0,0,Height*.4},{110,62,Height*.59},{},10);
        for (int I=0; I<40; ++I)
        {
            const double Angle = I*2.39996;
            const double Radius = FMath::Sqrt((I+.5)/40.);
            const double Size = R.FRandRange(12.f,24.f)*(1.25-.9*Radius);
            const double Z = FMath::Max(0., 1.-Radius*1.45)*Height;
            const V P(151.*Radius*FMath::Cos(Angle),64.*Radius*FMath::Sin(Angle),Z+Size*.3);
            const int Paint = I%3==0 ? Shale : (I%4==0 || Wall ? Brick : Concrete);
            Fragment(S,R,Paint,P,{1.32*Size,Size*.76,Size*.7},
                {R.FRandRange(-29.f,30.f),R.FRandRange(-80.f,80.f),R.FRandRange(-23.f,24.f)},I%2+4);
        }
        if (Wall)
        {
            // Torn stretcher courses and a piece of lintel.
            for (int Row=0; Row<5; ++Row)
                for (int I=0; I<6-Row; ++I)
                    S.Panel(I==0 ? Shale : Brick,{-72.+Row*8+I*24,16.-Row*4,29.+Row*10-I*2},
                        {23,16,10},.96,{},FRotator(-5,0,17));
            Fragment(S,R,Concrete,{27,-20,37},{67,17,12},{-20,6,28},5);
        }
        else
        {
            Fragment(S,R,Concrete,{-24,3,Height},{75,35,11},{17,-7,16},5);
            Fragment(S,R,Shale,{52,3,Height*.78},{38,31,15},{-24,18,21},6);
            if (Variant==0)
            {
                // Bent rods emerge together from the fractured end of the slab.
                for (int I=0; I<3; ++I)
                {
                    const V Start(3,-15.+I*14,44+I*3);
                    const V Elbow = Start + V(41,1,17.+I*4);
                    S.Rod(Rust,Start,Elbow,1.6,5);
                    S.Rod(Rust,Elbow,Elbow+V(18.+I*7,6.-I*9,31.-I*11),1.6,5);
                }
            }
            else
            {
                // A buckled, ripped steel channel across the lower pile.
                S.Panel(Rust,{-17,-12,38},{174,11,13},.94,{},FRotator(-14,16,22));
                S.Panel(Rust,{-17,-14,44},{175,22,3},.94,{},FRotator(-14,16,22));
            }
        }
        return S.Bake(Surface);
    }

    static void AddBox(UBodySetup* Body, V Centre, V Size)
    {
        FKBoxElem& Box = Body->AggGeom.BoxElems.Emplace_GetRef(Size.X,Size.Y,Size.Z);
        Box.Center = Centre;
    }

    // Keep the physics instances resident but only send a neighbourhood's
    // geometry to the mobile stereo renderer. A city-wide HISM can have
    // visible bounds even when every individual instance is out of range.
    static void DisplayNearby(AActor& Owner, UStaticMesh* Mesh, const TArray<FTransform>& Poses, int End)
    {
        auto* Visual = NewObject<UInstancedStaticMeshComponent>(&Owner);
        Visual->SetupAttachment(Owner.GetRootComponent());
        Visual->SetStaticMesh(Mesh);
        Visual->SetCanEverAffectNavigation(false);
        Visual->SetGenerateOverlapEvents(false);
        Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Visual->SetCastShadow(false);
        Visual->SetCullDistances(End*4/5,End);
        Visual->ComponentTags.Add(TEXT("StreetDetail"));
        Visual->RegisterComponent();

        UWorld* World=Owner.GetWorld();
        auto Refresh=[World, Visual, Poses, End, Last=FVector(0,0,-1.e7)]() mutable
        {
            const APawn* Player=UGameplayStatics::GetPlayerPawn(World,0);
            if (!Player) return;
            const FVector Eye=Player->GetActorLocation();
            if (FVector::DistSquared(Eye,Last)<FMath::Square(600.)) return;
            Last=Eye;
            // Cover movement between updates and the chase camera offset.
            TArray<FTransform> Nearby;
            for (const auto& Pose : Poses)
                if (FVector::DistSquared(Eye,Pose.GetLocation())<FMath::Square(End+2200.))
                    Nearby.Add(Pose);
            Visual->ClearInstances();
            Visual->AddInstances(Nearby,false,false,false);
        };
        Refresh();
        FTimerHandle Handle;
        World->GetTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(Visual,MoveTemp(Refresh)),.25f,true);
    }

    static void AddBatch(AActor& Owner, UStaticMesh* Mesh, const TArray<FTransform>& Poses, int Variant)
    {
        if (!Mesh || Poses.IsEmpty()) return;
        if (!Mesh->GetBodySetup()) Mesh->CreateBodySetup();
        UBodySetup* Body = Mesh->GetBodySetup();
        Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
        const bool Wreck=Variant>=3;
        if (Wreck)
        {
            AddBox(Body,{0,0,37},{428,174,72});
            if (Variant==3) AddBox(Body,{-28,0,94},{204,138,54});
            else AddBox(Body,{19,0,103},{106,136,70});
        }
        else
        {
            // The loose skirt is walkable. Only the mass of the pile blocks.
            const double H = FMath::Min(60.,Mesh->GetBoundingBox().Max.Z*.75);
            AddBox(Body,{0,0,H*.5},{169,89,H});
        }
        auto* Parts = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Owner);
        Parts->SetupAttachment(Owner.GetRootComponent());
        Parts->SetMobility(EComponentMobility::Static);
        Parts->SetStaticMesh(Mesh);
        Parts->SetCanEverAffectNavigation(false);
        Parts->SetGenerateOverlapEvents(false);
        Parts->SetCollisionProfileName(TEXT("BlockAll"));
        Parts->ComponentTags.Add(Wreck ? TEXT("StreetWreck") : TEXT("StreetRubble"));
        const bool Local=PLATFORM_ANDROID || FParse::Param(FCommandLine::Get(),TEXT("FarmMobileDebris"));
        if (Local)
        {
            Parts->SetHiddenInGame(true);
            DisplayNearby(Owner,Mesh,Poses,Wreck ? 7200 : 6000);
        }
        else Parts->SetCullDistances(14400,18000);
        Parts->AddInstances(Poses,false,false,false);
        Parts->RegisterComponent();
    }

    static bool ClearOfDoors(const V& P, double Reach)
    {
        using namespace InfectedStreets;
        const int32 First = int32(Algo::LowerBoundBy(Doors,FMath::FloorToInt(P.X)-1850,&FDoor::North));
        for (int32 I=First; I<int32(UE_ARRAY_COUNT(Doors)) && Doors[I].North<=P.X+1850; ++I)
        {
            const FDoor& Door = Doors[I];
            const double Along = Door.Along(P);
            if (Along>=-Door.Approach-Reach && Along<Reach && Door.Lateral(P)<Reach) return false;
        }
        return true;
    }

    // Reserve the centre of the actual curved road and all intersecting lanes.
    // Segment positions come from the same export used by the street fleet.
    static bool ClearOfRoads(const V& P, const V& Forward, double Span, double Width)
    {
        using namespace InfectedStreets;
        return !VisitNearby(P,1100.,[&](const FSegment& Road)
        {
            const V Axis = V(Road.DX,Road.DY,0).GetSafeNormal();
            const bool Crossing = FMath::Abs(V::DotProduct(Forward,Axis)) < .72;
            if (Crossing) return V::DistSquared2D(P,Road.Project(P)) < FMath::Square(Span+Road.Radius+160.);
            for (double End : {-Span,0.,Span})
            {
                const V Probe = P+Forward*End;
                if (V::DistSquared2D(Probe,Road.Project(Probe)) < FMath::Square(Width+178.)) return true;
            }
            return false;
        });
    }

    static bool Supported(UWorld& World, V& P, const V& F, bool Wreck, double Scale)
    {
        const double Span = (Wreck ? 235. : 163.)*Scale;
        const double Width = (Wreck ? 101. : 79.)*Scale;
        if (StreetClearance::BlocksCrossing(P, FMath::Sqrt(Span*Span+Width*Width))) return false;
        if (!ClearOfRoads(P,F,Span,Width) || !ClearOfDoors(P,Span+115.)) return false;
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(StreetAftermath),false);
        const double H = Wreck ? 82. : 54.;
        // Allow clearance around each live car, including its doors and
        // the first few metres needed to pull out along the curb.
        if (World.OverlapBlockingTestByChannel(P+V(0,0,H+19),F.Rotation().Quaternion(),ECC_Pawn,
            FCollisionShape::MakeBox(V(Span+38.,Width+15.,H)),Query)) return false;
        if (World.OverlapAnyTestByObjectType(P+V(0,0,92),F.Rotation().Quaternion(),
            FCollisionObjectQueryParams(ECC_WorldDynamic),FCollisionShape::MakeBox(V(Span+860.,Width+140.,85.)),Query))
            return false;
        const V Side(-F.Y,F.X,0);
        double Low=100., High=-100.;
        for (double End : {-.72,.72})
            for (double Edge : {-.69,.69})
            {
                const V Foot = P+F*(End*Span)+Side*(Edge*Width);
                FHitResult Hit;
                if (!World.LineTraceSingleByChannel(Hit,Foot+V(0,0,55),Foot-V(0,0,45),ECC_Pawn,Query)
                    || Hit.bStartPenetrating || Hit.ImpactNormal.Z<.97 || FMath::Abs(Hit.ImpactPoint.Z)>17.) return false;
                Low=FMath::Min(Low,Hit.ImpactPoint.Z);
                High=FMath::Max(High,Hit.ImpactPoint.Z);
            }
        if (High-Low>4.) return false;
        P.Z=Low;
        return true;
    }

    void Install(UWorld* World)
    {
        using namespace InfectedStreets;
        FRandomStream R(91547);
        TArray<FTransform> Batches[5];
        TMap<FIntPoint,TArray<V>> Used;
        for (const FSegment& Road : Segments)
        {
            const V Delta(Road.DX,Road.DY,0);
            const V Tangent=Delta.GetSafeNormal();
            const bool Long=Delta.SizeSquared()>FMath::Square(1500.);
            if (!Long && R.FRand()>.32f) continue;
            // A block is 40–48 m. Residential curves use much shorter chords.
            for (int Trial=0; Trial<(Long ? 3 : 1); ++Trial)
            {
                const double T=Long ? R.FRandRange(.23f,.77f) : .5f;
                const V Centre = V(Road.North,Road.East,0)+Delta*T;
                if (Protected(Centre)) continue;
                const bool Wreck = Road.Radius>=415 && R.FRand()<.36f;
                const double Scale = Wreck ? 1. : FMath::Min((Road.Radius-198.)/159.,double(R.FRandRange(.79f,1.24f)));
                const double Side = R.RandRange(0,1) ? 1. : -1.;
                const double Offset = Road.Radius-(Wreck ? 112. : 79.*Scale)-R.FRandRange(9.f,24.f);
                V P=Centre+V(-Tangent.Y,Tangent.X,0)*Side*Offset;
                if (Protected(P)) continue;
                const FIntPoint Cell(FMath::FloorToInt(P.X/1300.),FMath::FloorToInt(P.Y/1300.));
                const double Gap=R.FRandRange(690.f,1280.f);
                bool Near=false;
                for (int X=-1;X<=1 && !Near;++X)
                    for (int Y=-1;Y<=1 && !Near;++Y)
                        if (const auto* Points=Used.Find(Cell+FIntPoint(X,Y)))
                            Near=Points->ContainsByPredicate([&](const V& A){return V::DistSquared2D(A,P)<Gap*Gap;});
                if (Near) continue;
                const double Yaw=Tangent.Rotation().Yaw+(R.RandRange(0,1)?180.:0.)+R.FRandRange(-7.f,7.f);
                const FRotator Facing(0,Yaw,0);
                if (!Supported(*World,P,Facing.Vector(),Wreck,Scale)) continue;
                const int Index = Wreck ? R.RandRange(3,4) : R.RandRange(0,2);
                Batches[Index].Emplace(Facing,P,V(Scale,Scale,Wreck ? 1. : R.FRandRange(.79f,1.28f)));
                Used.FindOrAdd(Cell).Add(P);
            }
        }
        auto* Owner = World->SpawnActor<AActor>();
        if (!Owner) return;
        Owner->Tags.Add(TEXT("StreetAftermath"));
        auto* Root = NewObject<USceneComponent>(Owner);
        Root->SetMobility(EComponentMobility::Static);
        Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        for (int I=0; I<5; ++I)
            AddBatch(*Owner,I<3 ? BuildPile(I) : BuildWreck(I-3),Batches[I],I);
        UE_LOG(LogTemp,Display,TEXT("Street aftermath: %d rubble piles, %d wrecks"),
            Batches[0].Num()+Batches[1].Num()+Batches[2].Num(),Batches[3].Num()+Batches[4].Num());
    }
}
