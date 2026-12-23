#include "FarmGlazing.h"

#include "AshFarmWarehouse.h"
#include "EclipseBasin.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

namespace
{
using FBatchedMesh = UInstancedStaticMeshComponent;

// Matches ny_glazing.RECORD. A row describes a bank, never an individual actor.
struct FOpening
{
    FVector3f Center, Across, Up;
    uint8 Kind, Columns, Rows, Finish;
};
static_assert(sizeof(FOpening)==40);

enum EPart : uint8
{
    Clear, Smoke, Solid, Peak, RoofLight, Frame, PeakFrame, Edge,
    Slat, Rail, Flying, Count
};

struct FBatch
{
    TWeakObjectPtr<FBatchedMesh> Mesh;
    TArray<int32> Keys;
    TArray<FTransform> Pending;
    // Adjacent panes in the schedule usually belong to one facade. Reject
    // whole runs before asking the ISM for individual instance transforms.
    static constexpr int32 RunSize=16;
    TArray<FBox> Runs;

    void Queue(const FTransform& T,int32 Key=INDEX_NONE)
    {
        Pending.Add(T);
        if (Key!=INDEX_NONE) Keys.Add(Key);
    }

    void QueueCityPane(const FTransform& T,int32 Key,const FVector& Half)
    {
        if (Keys.Num()%RunSize==0) Runs.Emplace(ForceInit);
        Runs.Last()+=T.GetLocation()-Half;
        Runs.Last()+=T.GetLocation()+Half;
        Queue(T,Key);
    }
};

struct FPanelSet
{
    FBatch Parts[EPart::Count];
    TWeakObjectPtr<USceneComponent> Parent;
    void Destroy()
    {
        for (auto& Part:Parts)
            if (auto* Mesh=Part.Mesh.Get()) Mesh->DestroyComponent();
    }
};

struct FEntry
{
    FOpening Opening;
    int32 First;
};

constexpr double CellSize=4800.;
// Load one movement update before the glass itself becomes visible.
// Warehouse doors and the farm have separate fixed sets.
// Match the M_sash atlas transition in import_station.py. Leave room for
// third-person camera offsets beyond the laser's 160 m effective range.
constexpr int32 DistrictDrawCm=17500;
constexpr int32 DistrictLoadCm=DistrictDrawCm+1000;
FIntPoint CellAt(const FVector& P)
{
    return {int32(FMath::FloorToInt(P.X/CellSize)),int32(FMath::FloorToInt(P.Y/CellSize))};
}

struct FChip
{
    FVector Position,Velocity,Spin;
    FQuat Rotation;
    double Life,Width;
};

struct FImpact
{
    FPanelSet* Set=nullptr;
    EPart Part=Clear;
    int32 Index=INDEX_NONE;
    FVector Direction=FVector::ZeroVector;
    FVector Point=FVector::ZeroVector;
};
}

struct FFarmWindowScene
{
    UWorld* World=nullptr;
    TWeakObjectPtr<AActor> Owner;
    UStaticMesh* Meshes[EPart::Count]{};
    UMaterialInterface* Finishes[EPart::Count]{};
    UMaterialInterface* Vacant=nullptr;
    TMap<FIntPoint,TArray<FEntry>> Grid;
    TMap<FIntPoint,FPanelSet> Active;
    TMap<FIntPoint,FPanelSet> Blinds;
    TArray<FPanelSet> Fixed;
    TArray<FEntry> Estate;
    TArray<FChip> Splinters;
    FBatch Debris;
    TSet<int32> Broken;
    TSet<TWeakObjectPtr<UPrimitiveComponent>> Skylights;
    FVector LastEye=FVector::ZeroVector;
    int32 NextKey=0;
    bool bReady=false, bStarted=false, bPlaced=false, bHasRoofLights=false;

    void Flush(FPanelSet& Set)
    {
        for (int32 I=0;I<EPart::Count;++I)
        {
            auto& Batch=Set.Parts[I];
            if (Batch.Pending.IsEmpty()) continue;
            auto* Mesh=Batch.Mesh.Get();
            if (!Mesh)
            {
                USceneComponent* Parent=Set.Parent.Get();
                AActor* Container=Owner.Get();
                Mesh=NewObject<FBatchedMesh>(Container,NAME_None,RF_Transient);
                Mesh->SetupAttachment(Parent ? Parent : Container->GetRootComponent());
                Mesh->SetStaticMesh(Meshes[I]);
                if (Finishes[I]) Mesh->SetMaterial(0,Finishes[I]);
                Mesh->ComponentTags.Add(TEXT("FarmGlazing"));
                Mesh->SetCanEverAffectNavigation(false);
                Mesh->SetGenerateOverlapEvents(false);
                Mesh->SetCastShadow(false);
                // A single Midtown view can stream over 40,000 sashes. The
                // wall behind the beads already supplies the distance field.
                // Keep the folded profiles in the base pass and the glass
                // in its own translucent pass, out of Lumen's object tiles.
                Mesh->SetAffectDistanceFieldLighting(false);
                Mesh->SetVisibleInRayTracing(false);
                Mesh->SetRemoveSwap();
                Mesh->SetCollisionEnabled(I==Solid ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
                Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
                if (I==Solid) Mesh->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
                if (I==Slat || I==Rail) Mesh->SetCullDistances(2100,3000);
                // Keep the full hit-test and collision range even on a headset.
                else if (PLATFORM_ANDROID) Mesh->SetCullDistances(3300,4500);
                else Mesh->SetCullDistances(16000,DistrictDrawCm);
                Batch.Mesh=Mesh;
            }
            // Register the initial batch with its instances already present.
            // Subsequent fractures append to the existing component.
            Mesh->AddInstances(Batch.Pending,false,false,false);
            if (!Mesh->IsRegistered()) Mesh->RegisterComponent();
            Batch.Pending.Empty();
        }
    }

    // Each edge has a different length of glass left in its rebate. Seed the
    // fragments by pane ID so they survive streaming without storing meshes.
    void Fracture(FPanelSet& Set,const FTransform& T,int32 Key,bool bPeak)
    {
        FRandomStream R(Key+941);
        const FVector Dimensions=T.GetScale3D()*100.;
        const FQuat Q=T.GetRotation();
        for (int32 Side=0;Side<(bPeak?1:4);++Side)
        {
            const double W=Side%2 ? Dimensions.Y : Dimensions.X;
            const double H=Side%2 ? Dimensions.X : Dimensions.Y;
            const FQuat Rotate=Q*FQuat(FVector::UpVector,Side*HALF_PI);
            const double Offset=bPeak ? .45 : .5;
            double X=-W*.47;
            const double End=W*.47;
            while (X<End-W*.035)
            {
                const double Width=FMath::Min(End-X,W*R.FRandRange(.049f,.29f));
                const double Len=R.FRand();
                const double Height=FMath::Min(H*(.035+.21*Len*Len),Width*R.FRandRange(.26f,1.16f));
                const FVector Local(X+Width*.5,-H*Offset+Height*.47,0);
                const FQuat Lean=Rotate*FQuat(FVector::ForwardVector,R.FRandRange(-.07f,.07f));
                if (R.FRand()>.23f)
                    Set.Parts[Edge].Queue(FTransform(Lean,T.GetLocation()+Rotate.RotateVector(Local),
                                                   FVector(Width/100,Height/100,1)));
                X+=Width+W*R.FRandRange(.001f,.055f);
            }
        }
    }

    void Build(FPanelSet& Set,const FEntry& Entry,bool bBlinds,bool bCity=false)
    {
        const FOpening& Row=Entry.Opening;
        // Only the close-range pass needs the individual blades and lift
        // tapes of the blinds. Glass and its frame remain at longer ranges.
        if (bBlinds)
        {
            if (Row.Kind!=0 || !(Row.Finish&32) || Row.Center.Z>1890.f) return;
            FRandomStream Wear(Entry.First+7011);
            if (Wear.FRand()>.57f) return;
            const FVector U(Row.Across), V(Row.Up);
            const FQuat Q=FRotationMatrix::MakeFromXY(U,V).ToQuat();
            const double Span=U.Size()/Row.Columns, Rise=V.Size();
            const double Step=Wear.FRandRange(5.2f,7.3f);
            const double Drop=Wear.FRandRange(.18f,.87f);
            const auto Metal=Wear.FRand()<.56f ? Slat : Rail;
            const FQuat Tilt=Q*FQuat(FVector::ForwardVector,Wear.FRandRange(-.49f,.38f));
            for (int32 Col=0;Col<Row.Columns;++Col)
            {
                if (Wear.FRand()<.18f) continue;
                const FVector Top=FVector(Row.Center)+U*((Col+.5)/Row.Columns-.5)+V*.47;
                const int32 Num=FMath::FloorToInt(Rise*Drop*Wear.FRandRange(.65f,1.f)/Step);
                auto Piece=[&](EPart Part,FQuat Angle,FVector At,FVector Size)
                {
                    Set.Parts[Part].Queue(FTransform(Angle,Top+Q.RotateVector(At),Size*.01));
                };
                const double Depth=7.1;
                for (int32 J=0;J<Num;++J)
                    Piece(Metal,Tilt,FVector(0,-Step*(J+.5),Depth),FVector(Span*.94,Step*.87,.68));
                Piece(Rail,Q,FVector(0,-Step*Num,Depth),FVector(Span*.95,3.3,2.8));
                for (double Side:{-.32,.32})
                    Piece(Rail,Q,FVector(Span*Side,-Step*Num*.5,Depth-1.9),FVector(1.2,Step*Num,.48));
            }
            return;
        }
        const FVector Center(Row.Center),U(Row.Across),V(Row.Up);
        const FQuat Rotation=FRotationMatrix::MakeFromXY(U,V).ToQuat();
        const int32 Cols=Row.Columns,Rows=Row.Rows;
        const double W=U.Size()/Cols,H=V.Size()/Rows;
        const bool bPeak=Row.Kind==1;
        const bool bFrame=Row.Kind<=5;
        const double Trim=bFrame && !bPeak ? .935 : 1.;
        const EPart Part=bPeak ? Peak : Row.Kind==5 ? RoofLight : (Row.Finish&128) ? Solid :
            (Row.Finish%4==1 ? Smoke : Clear);
        // A full untrimmed rectangle, including a margin for ISM float storage,
        // also encloses the smaller triangular panes and the inset glass.
        const FVector Half=Rotation.GetAxisX().GetAbs()*(W*.5)+Rotation.GetAxisY().GetAbs()*(H*.5)+FVector(1.);
        for (int32 Y=0;Y<Rows;++Y) for (int32 X=0;X<Cols;++X)
        {
            const FVector At=Center+U*((X+.5)/Cols-.5)+V*((Y+.5)/Rows-.5);
            if (bFrame && (!bCity || !PLATFORM_ANDROID))
                Set.Parts[bPeak ? PeakFrame : Frame].Queue(FTransform(Rotation,At,FVector(W/100,H/100,1)));
            const int32 Key=Entry.First+Y*Cols+X;
            const FTransform Transform(Rotation,At,FVector(W*Trim/100,H*Trim/100,bPeak ? 1. : .012));
            if (Broken.Contains(Key)) Fracture(Set,Transform,Key,bPeak);
            else if (bCity) Set.Parts[Part].QueueCityPane(Transform,Key,Half);
            else Set.Parts[Part].Queue(Transform,Key);
        }
    }

    void StationGlass(const TArray<FEntry>& Records)
    {
        static const FName Names[]={TEXT("Shell"),TEXT("Roof"),TEXT("PeopleDoor"),
            TEXT("DispatchWindows"),TEXT("SeedRoomEnvelope"),TEXT("SeedRoomDoor"),TEXT("SeedServiceDoor")};
        for (TActorIterator<AAshFarmWarehouse> It(World);It;++It)
        {
            TInlineComponentArray<UStaticMeshComponent*> Components(*It);
            for (auto* Part:Components)
            {
                if (!Part->GetStaticMesh()) continue;
                for (int32 I=0;I<UE_ARRAY_COUNT(Names);++I)
                {
                    if (!Part->ComponentHasTag(Names[I])) continue;
                    const int32 Slot=Part->GetMaterialIndex(TEXT("glass"));
                    if (Slot<0) continue;
                    FPanelSet& Set=Fixed.AddDefaulted_GetRef();
                    Set.Parent=Part;
                    for (const FEntry& Record:Records)
                    {
                        if (Record.Opening.Kind!=16+I) continue;
                        Build(Set,{Record.Opening,NextKey},false);
                        NextKey+=Record.Opening.Columns*Record.Opening.Rows;
                    }
                    Flush(Set);
                    // Replace only the glass section. Hinges, gaskets, pivots,
                    // old door and partition collision stay with the station.
                    if (Set.Parts[Clear].Mesh.IsValid()) Part->SetMaterial(Slot,Vacant);
                }
            }
        }
    }

    void BindSkylights(AEclipseBasin* Basin)
    {
        // Before the schedule loads the original glass must stay visible.
        // Read() handles existing actors, while delayed spawns call us directly.
        if (!bHasRoofLights || !IsValid(Basin) || Basin->GetWorld()!=World) return;
        TInlineComponentArray<UStaticMeshComponent*> Components(Basin);
        for (auto* Part:Components)
        {
            const UStaticMesh* Asset=Part->GetStaticMesh();
            if (!Asset || (Asset->GetFName()!=TEXT("SM_TideHouse") &&
                           Asset->GetFName()!=TEXT("SM_FluxHouse")) || Skylights.Contains(Part)) continue;
            const int32 Slot=Part->GetMaterialIndex(TEXT("glass"));
            if (Slot==INDEX_NONE) continue;
            Part->SetMaterial(Slot,Vacant);
            Skylights.Add(Part);
        }
    }

    bool Read()
    {
        TArray<uint8> Bytes;
        if (!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("0_/Glazing/Windows.bin"))) ||
            Bytes.Num()<8 || FMemory::Memcmp(Bytes.GetData(),"AFGL",4)) return false;
        uint32 CountRows=0;
        FMemory::Memcpy(&CountRows,Bytes.GetData()+4,4);
        if (8+uint64(CountRows)*sizeof(FOpening)!=uint64(Bytes.Num())) return false;
        TArray<FEntry> Station;
        for (uint32 I=0;I<CountRows;++I)
        {
            FOpening Row;
            FMemory::Memcpy(&Row,Bytes.GetData()+8+I*sizeof(Row),sizeof(Row));
            if (Row.Kind>=16) { Station.Add(FEntry{Row,0}); continue; }
            // Older schedules included wall surfaces without pane IDs.
            if (Row.Kind==2 || Row.Kind==3) continue;
            if (Row.Kind==5) bHasRoofLights=true;
            Grid.FindOrAdd(CellAt(FVector(Row.Center))).Add(FEntry{Row,NextKey});
            NextKey+=Row.Columns*Row.Rows;
        }
        const int32 Before=NextKey;
        StationGlass(Station);
        for (TActorIterator<AEclipseBasin> It(World);It;++It) BindSkylights(*It);
        UE_LOG(LogTemp,Display,TEXT("GLAZING_CLERESTORIES %d"),Skylights.Num());
        UE_LOG(LogTemp,Display,TEXT("GLAZING_SCHEDULE panes=%d farm=%d warehouse=%d sectors=%d"),
               NextKey,Estate.Num(),NextKey-Before,Grid.Num());
        return true;
    }

    void Stream(const FVector& Eye)
    {
        if (bPlaced && FVector::DistSquared2D(LastEye,Eye)<FMath::Square(550.)) return;
        LastEye=Eye;
        bPlaced=true;
        auto Nearby=[this,&Eye](TMap<FIntPoint,FPanelSet>& Sets,int32 Radius,bool bBlinds)
        {
            const FIntPoint Center=CellAt(Eye);
            auto Distance=[&Eye](FIntPoint Cell)
            {
                const double X=FMath::Max(0.,FMath::Abs(Eye.X-(Cell.X+.5)*CellSize)-CellSize*.5);
                const double Y=FMath::Max(0.,FMath::Abs(Eye.Y-(Cell.Y+.5)*CellSize)-CellSize*.5);
                return X*X+Y*Y;
            };
            for (auto It=Sets.CreateIterator();It;++It)
            {
                if (Distance(It.Key())>FMath::Square(Radius+1900.))
                {
                    It.Value().Destroy();
                    It.RemoveCurrent();
                }
            }
            const int32 Span=FMath::CeilToInt(Radius/CellSize);
            for (int32 X=-Span;X<=Span;++X) for (int32 Y=-Span;Y<=Span;++Y)
            {
                const FIntPoint Cell=Center+FIntPoint(X,Y);
                if (Distance(Cell)>FMath::Square(double(Radius)) || Sets.Contains(Cell)) continue;
                const auto* Entries=Grid.Find(Cell);
                if (!Entries) continue;
                FPanelSet& Set=Sets.Add(Cell);
                // Only streamed city windows omit the separate trim in stereo.
                // Keep pane IDs, dimensions and the fixed farm/warehouse frames.
                for (const auto& Entry:*Entries) Build(Set,Entry,bBlinds,true);
                Flush(Set);
            }
        };
        Nearby(Active,DistrictLoadCm,false);
        if (!PLATFORM_ANDROID) Nearby(Blinds,3950,true);
    }

    void Launch(const FTransform& Pane,const FImpact& Hit,int32 Key);
    void Fall(float Delta);
    bool Trace(FVector Start,FVector End,FHitResult& Wall,bool bPreview);
};

bool FFarmWindowScene::Trace(FVector Start,FVector End,FHitResult& Wall,bool bPreview)
{
    const FVector Delta=End-Start;
    double Best=Delta.Size();
    if (Best<1. || Start.ContainsNaN() || End.ContainsNaN()) return false;
    const FVector D=Delta/Best;
    // Only existing solid surfaces can occlude a light. Cities use analytic
    // pane intersections, avoiding a separate Chaos body per high-rise pane.
    // A sphere sweep reports the centre in Location, but occlusion starts
    // at the surface. Project its contact point onto the projectile axis.
    const double Limit=Wall.bBlockingHit ? (Wall.ImpactPoint-Start).Dot(D)+3. : Best;
    const auto* Box=Cast<UBoxComponent>(Wall.GetComponent());
    const bool bSkylight=Skylights.Contains(Wall.GetComponent());
    if (bSkylight && !Wall.Location.Equals(Wall.ImpactPoint))
    {
        // A rocket can touch the 18 cm roof slab before its centre reaches
        // the embedded pane. Only a matching roof light may pass Limit.
        const double Incidence=FMath::Abs(Wall.ImpactNormal.Dot(D));
        if (Incidence>.01)
            Best=FMath::Max(Best,Wall.Distance+(FVector::Dist(Wall.Location,Wall.ImpactPoint)+9.5)/Incidence);
    }
    FImpact Hit;
    auto Test=[&](FPanelSet& Set)
    {
        const bool bOwnBox=Box && Set.Parent.IsValid() && Box->GetAttachParent()==Set.Parent.Get();
        for (EPart Part:{Clear,Smoke,Solid,Peak,RoofLight})
        {
            auto& Batch=Set.Parts[Part];
            auto* Mesh=Batch.Mesh.Get();
            const double Reach=bOwnBox || (Part==RoofLight && bSkylight) ? Best : FMath::Min(Best,Limit);
            if (!Mesh || !FMath::LineBoxIntersection(Mesh->Bounds.GetBox().ExpandBy(1.),Start,Start+D*Reach,D*Reach))
                continue;
            const bool bUseRuns=Batch.Keys.Num()>FBatch::RunSize && !Batch.Runs.IsEmpty() &&
                Mesh->GetComponentTransform().Equals(FTransform::Identity);
            for (int32 I=0;I<Batch.Keys.Num();++I)
            {
                if (bUseRuns && I%FBatch::RunSize==0 &&
                    !FMath::LineBoxIntersection(Batch.Runs[I/FBatch::RunSize],Start,Start+D*Reach,D*Reach))
                {
                    I+=FBatch::RunSize-1;
                    continue;
                }
                FTransform T;
                if (!Mesh->GetInstanceTransform(I,T,true)) continue;
                const FVector N=T.GetRotation().GetAxisZ();
                const double Denom=D.Dot(N);
                if (FMath::Abs(Denom)<.0001) continue;
                const double Distance=(T.GetLocation()-Start).Dot(N)/Denom;
                if (Distance<1. || Distance>Reach || Distance>Best) continue;
                const FVector P=Start+D*Distance;
                // A door's own movement blocker encloses its pane. Do not
                // relax the occlusion distance for walls behind that door.
                if (Distance>Limit)
                {
                    const bool bInside=bOwnBox &&
                        (Box->GetComponentTransform().InverseTransformPosition(P).GetAbs()-
                         Box->GetUnscaledBoxExtent()).GetMax()<.5;
                    const bool bInset=Part==RoofLight && bSkylight &&
                        FMath::Abs((P-Wall.ImpactPoint).Dot(N))<=9.5 &&
                        FMath::Abs(Wall.ImpactNormal.Dot(N))>.998;
                    if (!bInside && !bInset) continue;
                }
                const FVector Local=T.InverseTransformPosition(P);
                const double Half=Part==Peak ? 46. : 49.5;
                if (FMath::Abs(Local.Y)>Half || FMath::Abs(Local.X)>
                    (Part==Peak ? (Half-Local.Y)*.5 : Half)) continue;
                Hit={&Set,Part,I,D,P};
                Best=Distance;
            }
        }
    };
    for (auto& Pair:Active) Test(Pair.Value);
    for (auto& Set:Fixed) Test(Set);
    if (!Hit.Set) return false;
    FBatch& Batch=Hit.Set->Parts[Hit.Part];
    auto* Mesh=Batch.Mesh.Get();
    FTransform Local;
    if (!Mesh->GetInstanceTransform(Hit.Index,Local,false)) return false;
    const FTransform Pane=Local*Mesh->GetComponentTransform();
    FVector Normal=Pane.GetRotation().GetAxisZ();
    if (Normal.Dot(D)>0.) Normal=-Normal;
    FHitResult Glass(Mesh->GetOwner(),Mesh,Hit.Point,Normal);
    Glass.bBlockingHit=true;
    Glass.TraceStart=Start;
    Glass.TraceEnd=End;
    Glass.Distance=Best;
    Glass.Time=FMath::Min(1.,Best/Delta.Size());
    if (bPreview)
    {
        Wall=Glass;
        return true;
    }
    const int32 Key=Batch.Keys[Hit.Index];
    if (!Mesh->RemoveInstance(Hit.Index)) return false;
    if (Mesh->SupportsRemoveSwap())
    {
        // The last pane inherits the broken pane's slot. Union its old run
        // into the destination so subsequent rays can still reach it.
        if (!Batch.Runs.IsEmpty() && Hit.Index/FBatch::RunSize!=(Batch.Keys.Num()-1)/FBatch::RunSize)
            Batch.Runs[Hit.Index/FBatch::RunSize]+=Batch.Runs[(Batch.Keys.Num()-1)/FBatch::RunSize];
        Batch.Keys.RemoveAtSwap(Hit.Index,1,EAllowShrinking::No);
    }
    else
    {
        Batch.Keys.RemoveAt(Hit.Index);
        Batch.Runs.Reset();
    }
    Broken.Add(Key);
    Fracture(*Hit.Set,Local,Key,Hit.Part==Peak);
    Flush(*Hit.Set);
    Launch(Pane,Hit,Key);
    Wall=Glass;
    return true;
}

void FFarmWindowScene::Launch(const FTransform& Pane,const FImpact& Hit,int32 Key)
{
    FRandomStream Rand(Key*17+31);
    if (!Debris.Mesh.IsValid())
    {
        FPanelSet Temp;
        Temp.Parts[Flying].Queue(FTransform::Identity);
        Flush(Temp);
        Debris.Mesh=Temp.Parts[Flying].Mesh;
        Debris.Mesh->ClearInstances();
    }
    const FQuat Q=Pane.GetRotation();
    const FVector Scale=Pane.GetScale3D();
    for (int32 I=0;I<22 && Splinters.Num()<132;++I)
    {
        const FVector P=Pane.GetLocation()+Q.RotateVector(FVector(
            Scale.X*Rand.FRandRange(-41,41),Scale.Y*Rand.FRandRange(-40,40),0));
        if (Hit.Part==Peak && Pane.InverseTransformPosition(P).Y>0 && I%2) continue;
        const FVector V=(P-Hit.Point).GetSafeNormal()*Rand.FRandRange(65,177)
            +Hit.Direction*Rand.FRandRange(-84,215)+Rand.VRand()*64.;
        Splinters.Add(FChip{P,V,Rand.VRand()*Rand.FRandRange(4,16),Q,Rand.FRandRange(.6,1.24),
                            Rand.FRandRange(.047,.19)*FMath::Min3(1.,Scale.X,Scale.Y)});
    }
    Fall(0);
}

void FFarmWindowScene::Fall(float Delta)
{
    auto* Mesh=Debris.Mesh.Get();
    if (!Mesh || Splinters.IsEmpty()) return;
    TArray<FTransform> Transforms;
    for (int32 I=Splinters.Num()-1;I>=0;--I)
    {
        auto& Chip=Splinters[I];
        Chip.Life-=Delta;
        if (Chip.Life<=0)
        {
            Splinters.RemoveAtSwap(I,1,EAllowShrinking::No);
            continue;
        }
        const FVector G(0,0,World->GetGravityZ());
        const FVector End=Chip.Position+(Chip.Velocity+G*(.5*Delta))*Delta;
        Chip.Velocity+=G*Delta;
        FHitResult Impact;
        if (Delta>0 && World->LineTraceSingleByChannel(Impact,Chip.Position,End,ECC_WorldStatic))
        {
            Chip.Position=Impact.ImpactPoint+Impact.ImpactNormal;
            Chip.Velocity=Chip.Velocity.MirrorByVector(Impact.ImpactNormal)*.26;
            Chip.Spin*=.35;
        }
        else Chip.Position=End;
        Chip.Rotation=FQuat(Chip.Spin.GetSafeNormal(),Chip.Spin.Size()*Delta)*Chip.Rotation;
        const double Size=Chip.Width*FMath::Min(1.,Chip.Life*6.);
        Transforms.Emplace(Chip.Rotation,Chip.Position,FVector(Size,Size*1.45,.32));
    }
    if (Transforms.Num()!=Mesh->GetInstanceCount())
    {
        Mesh->ClearInstances();
        if (!Transforms.IsEmpty()) Mesh->AddInstances(Transforms,false,false,false);
    }
    else Mesh->BatchUpdateInstancesTransforms(0,Transforms,false,true,true);
}

void UFarmWindowSystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    Scene=MakeShared<FFarmWindowScene>();
    Scene->World=GetWorld();
}

void UFarmWindowSystem::Deinitialize()
{
    Scene.Reset();
    Resources.Empty();
    Super::Deinitialize();
}

TStatId UFarmWindowSystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFarmWindowSystem,STATGROUP_Tickables);
}

void UFarmWindowSystem::AddPane(AActor* Owner,FVector Center,FVector Across,FVector Up,bool bSolid)
{
    if (!Scene || !IsValid(Owner) || Across.IsNearlyZero() || Up.IsNearlyZero()) return;
    const FOpening Pane{FVector3f(Center),FVector3f(Across),FVector3f(Up),8,1,1,uint8(bSolid ? 128 : 0)};
    FEntry Entry{Pane,Scene->NextKey++};
    if (!Scene->bReady) Scene->Estate.Add(Entry);
    else
    {
        Scene->Build(Scene->Fixed[0],Entry,false);
        Scene->Flush(Scene->Fixed[0]);
    }
}

void UFarmWindowSystem::RegisterBasinSkylights(AEclipseBasin* Basin)
{
    if (!Scene || !Scene->bReady || !Scene->Owner.IsValid()) return;
    const int32 Before=Scene->Skylights.Num();
    Scene->BindSkylights(Basin);
    if (Scene->Skylights.Num()!=Before)
        UE_LOG(LogTemp,Display,TEXT("GLAZING_CLERESTORIES %d"),Scene->Skylights.Num());
}

void UFarmWindowSystem::Tick(float DeltaTime)
{
    if (!Scene || !GetWorld()->IsGameWorld()) return;
    FFarmWindowScene& S=*Scene;
    if (!S.bStarted)
    {
        S.bStarted=true;
        if (UGameplayStatics::GetCurrentLevelName(this,true)!=TEXT("Main")) return;
        auto Mesh=[this](const TCHAR* Name)
        {
            UStaticMesh* Asset=LoadObject<UStaticMesh>(nullptr,Name);
            Resources.Add(Asset);
            return Asset;
        };
        auto Finish=[this](const TCHAR* Name)
        {
            UMaterialInterface* Asset=LoadObject<UMaterialInterface>(nullptr,
                *(FString(TEXT("/Game/0_/Warehouse/Greyline/Materials/M_"))+Name));
            Resources.Add(Asset);
            return Asset;
        };
        S.Meshes[Slat]=S.Meshes[Rail]=S.Meshes[RoofLight]=S.Meshes[Smoke]=S.Meshes[Solid]=S.Meshes[Clear]=
            Mesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
        S.Meshes[Frame]=Mesh(TEXT("/Game/0_/Glazing/SM_SashFrame"));
        S.Meshes[PeakFrame]=Mesh(TEXT("/Game/0_/Glazing/SM_PeakFrame"));
        S.Meshes[Peak]=Mesh(TEXT("/Game/0_/Glazing/SM_PeakLite"));
        S.Meshes[Edge]=Mesh(TEXT("/Game/0_/Glazing/SM_GlassEdge"));
        S.Meshes[Flying]=Mesh(TEXT("/Game/0_/Glazing/SM_GlassFlake"));
        S.Finishes[RoofLight]=S.Finishes[Clear]=S.Finishes[Solid]=S.Finishes[Peak]=Finish(TEXT("WindowGlass"));
        S.Finishes[Slat]=Finish(TEXT("zinc"));
        S.Finishes[Rail]=Finish(TEXT("steel"));
        S.Finishes[Smoke]=Finish(TEXT("WindowSmoke"));
        S.Finishes[Edge]=S.Finishes[Flying]=Finish(TEXT("WindowShard"));
        S.Vacant=Finish(TEXT("WindowVacant"));
        if (Resources.Contains(nullptr))
        {
            UE_LOG(LogTemp,Error,TEXT("Missing a required Farm glazing asset"));
            return;
        }
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags|=RF_Transient;
        S.Owner=GetWorld()->SpawnActor<AActor>(Spawn);
        if (!S.Owner.IsValid()) return;
        auto* Root=NewObject<USceneComponent>(S.Owner.Get());
        S.Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        S.Owner->Tags.Add(TEXT("FarmGlazing"));
        auto& Farm=S.Fixed.AddDefaulted_GetRef();
        for (const auto& Record:S.Estate) S.Build(Farm,Record,false);
        S.Flush(Farm);
        if (!S.Read()) UE_LOG(LogTemp,Error,TEXT("Missing or invalid glazing schedule"));
        S.bReady=true;
    }
    if (!S.bReady || !S.Owner.IsValid()) return;
    if (auto* PC=GetWorld()->GetFirstPlayerController())
    {
        FVector Eye;
        FRotator Aim;
        PC->GetPlayerViewPoint(Eye,Aim);
        S.Stream(Eye);
    }
    S.Fall(DeltaTime);
}

bool UFarmWindowSystem::Strike(FVector Start,FVector End,AActor* Ignore,bool bPreview)
{
    FHitResult Wall;
    FCollisionQueryParams Params(SCENE_QUERY_STAT(WindowOcclusion),true,Ignore);
    GetWorld()->LineTraceSingleByChannel(Wall,Start,End,ECC_Visibility,Params);
    return Intercept(Start,End,Wall,bPreview);
}

bool UFarmWindowSystem::Intercept(FVector Start,FVector End,FHitResult& Hit,bool bPreview)
{
    return Scene && Scene->bReady && Scene->Owner.IsValid() && Scene->Trace(Start,End,Hit,bPreview);
}

int32 UFarmWindowSystem::BrokenCount() const
{
    return Scene ? Scene->Broken.Num() : 0;
}
