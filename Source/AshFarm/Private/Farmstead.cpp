#include "Farmstead.h"
#include "CitySupplies.h"
#include "FarmGlazing.h"
#include "ExpeditionLoadout.h"
#include "FarmPlayerController.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "HandPump.h"
#include "AshFarm.h"
#include "PlantBed.h"
#include "PlantBase.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "TimerManager.h"

namespace Farmstead
{
// Architectural coordinates in cm: east, north, elevation. The level uses +X north.
static FVector P(double E,double N,double H) { return FVector(N,E,H); }

static UMaterialInterface* Finish(const FString& Name)
{
    return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/0_/Farmstead/M_%s.M_%s"),*Name,*Name));
}

static AActor* Assembly(UWorld* W,FVector At=FVector::ZeroVector)
{
    auto* Owner=W->SpawnActor<AActor>();
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Owner->SetActorLocation(At);
    Owner->Tags.Add("GreylineEstate");
    return Owner;
}

static void PlantMaterials(UInstancedStaticMeshComponent* Rows)
{
    UStaticMesh* Mesh=Rows->GetStaticMesh();
    for (int I=0;I<Mesh->GetStaticMaterials().Num();++I)
    {
        auto* Source=Mesh->GetMaterial(I);
        const bool Leaves=Source && Source->GetName().Contains(TEXT("Leaves"));
        Rows->SetMaterial(I,Finish(Leaves?TEXT("leaves"):TEXT("crops")));
    }
}

struct FKit
{
    AActor* Owner;
    TMap<FString,UInstancedStaticMeshComponent*> Groups;
    bool bStructural;
    bool bCampusWide=false;
    explicit FKit(AActor* In,bool bCastStructuralShadows=false):Owner(In),bStructural(bCastStructuralShadows) {}
    FKit(const FKit&)=delete;
    FKit& operator=(const FKit&)=delete;

    ~FKit()
    {
        // All transforms are local. Register the completed batches once, so the
        // renderer, physics and navigation never see a partially built facade.
        for (const auto& Pair:Groups)
        {
            if (auto* Tree=Cast<UHierarchicalInstancedStaticMeshComponent>(Pair.Value))
                Tree->BuildTreeIfOutdated(false,true);
            Pair.Value->RegisterComponent();
        }
    }

    UInstancedStaticMeshComponent* Batch(const FString& Mat,bool Round=false,bool Solid=false,UStaticMesh* Crop=nullptr)
    {
        const FString Key=Mat+(Round?TEXT("C"):TEXT("B"))+(Solid?TEXT("+"):TEXT("-"));
        auto*& Part=Groups.FindOrAdd(Key);
        if (!Part)
        {
            // The two campus-wide decoration batches span both ends of the
            // farm. Cull invisible clusters in stereo, keeping all instances.
            if (PLATFORM_ANDROID && bCampusWide && !Solid && !Crop && Mat!=TEXT("glass"))
            {
                auto* Tree=NewObject<UHierarchicalInstancedStaticMeshComponent>(Owner);
                Tree->bAutoRebuildTreeOnInstanceChanges=false;
                Tree->bEnableDensityScaling=false;
                Part=Tree;
            }
            else Part=NewObject<UInstancedStaticMeshComponent>(Owner);
            Part->SetupAttachment(Owner->GetRootComponent());
            Part->SetStaticMesh(Crop?Crop:LoadObject<UStaticMesh>(nullptr,Round?
                TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));
            if (Crop) PlantMaterials(Part);
            else Part->SetMaterial(0,Finish(Mat));
            Part->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));
            Part->SetCanEverAffectNavigation(Solid);
            Part->SetGenerateOverlapEvents(false);
            if (!Solid) Part->SetVisibleInRayTracing(false);
            // Trim and decals sit on a separate wall or floor that already supplies occlusion.
            if (!Solid && !bStructural) Part->SetAffectDistanceFieldLighting(false);
            Part->SetCastShadow((Solid || bStructural) && Mat!=TEXT("glass"));
        }
        return Part;
    }
    void B(const char* M,double E,double N,double Z,double W,double L,double H,bool Solid=false,FRotator R=FRotator::ZeroRotator)
    {
        Batch(M,false,Solid)->AddInstance(FTransform(R,P(E,N,Z),P(W,L,H)/100.));
    }
    void Storage(FVector Front,double Yaw,FVector2D Size,bool Door,ECitySupply Kind,int Count)
    {
        const FTransform Face(FRotator(0,Yaw,0),Front);
        if (auto* Items=Owner->GetWorld()->GetSubsystem<UCitySupplies>())
            Items->PlaceStorage(Owner,Face*Owner->GetActorTransform(),Size,Door,Kind,Count);
    }
    void C(const char* M,double E,double N,double Z,double Radius,double H,bool Solid=false)
    {
        Batch(M,true,Solid)->AddInstance(FTransform(FQuat::Identity,P(E,N,Z),FVector(Radius*2,Radius*2,H)/100.));
    }
    // Vertical face of a gauge or fan on a north/south wall. As with Beam,
    // decorative metalwork always goes into the non-colliding instance batch.
    void Disc(const char* M,double E,double N,double Z,double Radius,double Depth)
    {
        Batch(M,true,false)->AddInstance(FTransform(FRotator(90,0,0),P(E,N,Z),
            FVector(Radius*2,Radius*2,Depth)/100.));
    }
    void Louvres(int E,int N,int Z,int W,int Rows)
    {
        B("dark",E,N,Z,W,10,Rows*14+10);
        for(int I=0;I<Rows;++I)
            B("zinc",E,N-9,Z+14*I-7*(Rows-1),W-12,20,5,false,FRotator(27,0,0));
    }
    void Beam(const char* M,FVector A,FVector End,double W,double D=0)
    {
        const FVector Axis=End-A;
        Batch(M)->AddInstance(FTransform(FRotationMatrix::MakeFromX(Axis).ToQuat(),(A+End)/2,
            FVector(Axis.Size(),W,D>0?D:W)/100.));
    }
    void Light(double E,double N,double Z,float Power,float Reach,FLinearColor Tint=FLinearColor(1,.56f,.22f))
    {
        auto* Lamp=NewObject<UPointLightComponent>(Owner);
        Lamp->SetupAttachment(Owner->GetRootComponent());
        Lamp->SetRelativeLocation(P(E,N,Z));
        Lamp->SetLightColor(Tint);
        Lamp->SetIntensity(Power);
        Lamp->SetAttenuationRadius(Reach);
        Lamp->SetCastShadows(false);
        Lamp->RegisterComponent();
    }
    void Rail(int E,int N,int Z,int Length)
    {
        for (int H:{42,96}) B("steel",E,N,Z+H,Length,6,5);
        for (int I=0;I<=Length;I+=100) B("steel",E-Length/2+I,N,Z+50,6,6,100);
    }
    void Crate(int E,int N,int Z)
    {
        B("wood",E,N,Z+43,100,85,86,true);
        for (int H:{8,77}) B("rust",E,N,Z+H,104,90,8);
        for (int D:{-42,42}) B("dark",E+D,N,Z+43,6,92,88);
        B("paper",E,N-44,Z+49,28,3,13);
    }
    // The dimensions run between the centres of the outer stops. Keep the
    // glazing and the two-sided rebate on the same axes, including roof lights.
    void Sash(FVector Centre,FVector Across,FVector Up,int Cols,int Rows,bool Solid,
              const char* FinishMat="zinc",double Bar=5.,double Depth=14.)
    {
        const FVector U=Across/Cols,V=Up/Rows;
        const double W=U.Size(),H=V.Size();
        const FQuat Rotation=FRotationMatrix::MakeFromXY(U,V).ToQuat();
        auto Stop=[&](const FVector& At,double Width,double Height)
        {
            const double Projection=Depth+(Width>Height?1.:0.);
            Batch("dark")->AddInstance(FTransform(Rotation,At,FVector(Width,Height,Projection)/100.));
            Batch(FinishMat)->AddInstance(FTransform(Rotation,At,FVector(Width-2,Height-2,Projection+3)/100.));
        };
        for(int I=0;I<=Cols;++I)
            Stop(Centre+U*(I-.5*Cols),Bar,H*Rows+Bar);
        for(int J=0;J<=Rows;++J)
            Stop(Centre+V*(J-.5*Rows),W*Cols+Bar,Bar);

        const FTransform& World=Owner->GetActorTransform();
        const FVector Span=World.TransformVector(U*((W-Bar+1)/W));
        const FVector Rise=World.TransformVector(V*((H-Bar+1)/H));
        for(int I=0;I<Cols;++I) for(int J=0;J<Rows;++J)
        {
            const FVector At=Centre+U*(I+.5-.5*Cols)+V*(J+.5-.5*Rows);
            FarmGlazing::Add(Owner,World.TransformPosition(At),Span,Rise,Solid);
        }
    }
    void Window(int E,int N,double Z,double W,double H,int Cols,int Rows)
    {
        Sash(P(E,N,Z),P(W,0,0),P(0,0,H),Cols,Rows,true,"steel",6,23);
        B("slate",E,N-8,Z-H/2-6,W+20,41,9);
        B("zinc",E,N-22,Z+H/2+8,W+18,55,7);
        for(int D:{-1,1})
        {
            B("dark",E+D*(W/2+6),N-9,Z,8,20,H+9);
            for(int J:{-1,1}) B("brass",E+D*(W/2+6),N-20,Z+J*(H/2-8),4,4,4);
        }
    }
    void Door(int E,int N,int Z)
    {
        B("dark",E,N,Z+129,196,21,258);
        B("wood",E,N-12,Z+125,170,8,244);
        for (int D:{-75,0,75}) B("steel",E+D,N-21,Z+124,6,6,243);
        B("brass",E+16,N-26,Z+115,6,7,26);
        B("dark",E,N-30,Z+273,90,39,11);
        B("warm",E,N-32,Z+265,74,27,7);
    }
    void Solar(int E,int N,int Z,int W,int L,double Angle)
    {
        FRotator R(0,0,Angle);
        const FVector Origin=P(E,N,Z);
        B("zinc",E,N,Z,W,L,12,false,R);
        for (int I=0;I<4;++I) for (int J=0;J<6;++J)
        {
            FVector Q=Origin+R.RotateVector(P((I-1.5)*W/4.,(J-2.5)*L/6.,9));
            B("cell",Q.Y,Q.X,Q.Z,W/4.-4,L/6.-4,7,false,R);
        }
    }
};

void LabWindows(AActor* Owner)
{
    FKit K(Owner);
    // Each rafter runs down the 15 degree slope toward the east wall.
    // In the laboratory's coordinate system north is local X and east is Y.
    const double Pitch=FMath::Tan(FMath::DegreesToRadians(15.));
    K.Sash(P(435,0,291),P(0,780,0),P(-334,0,334*Pitch),6,3,true,"zinc",6,10);
    K.Sash(P(595,0,151),P(0,780,0),P(0,0,196),6,2,true,"steel",7,13);
    K.B("zinc",603,0,50,24,807,7);
    for(int D:{-1,1})
    {
        const int N=395*D;
        K.Sash(P(430,N,129.5),P(330,0,0),P(0,0,153),6,1,true);
        for(int I=0;I<6;++I)
        {
            const double E=265+(I+.5)*55;
            const double Roof=291+(435-E)*Pitch;
            const double Head=Roof-13;
            K.Sash(P(E,N,(206+Head)/2),P(55,0,0),P(0,0,Head-206),1,1,true);
            K.B("steel",E,N,Roof-6,55,15,16);
        }
        K.B("zinc",430,N+D*7,51,332,22,8);
    }
}

void Refresh(APlantBed* Bed,UStaticMesh* Mesh)
{
    if (!Bed->ActorHasTag("ProductionField")) return;
    auto* Rows=Bed->FindComponentByClass<UInstancedStaticMeshComponent>();
    if (!Rows) return;
    Rows->ClearInstances();
    Rows->SetStaticMesh(Mesh);
    if (!Mesh || !IsValid(Bed->CurrentPlant)) return;
    PlantMaterials(Rows);
    const auto& Config=Bed->CurrentPlant->GetConfig();
    const FName Seed=Config.SeedItemId;
    const int Stage=Bed->CurrentPlant->GetVisualStage();
    const bool Tall=Seed=="Seed_Corn";
    const double Span=Tall?102:Seed=="Seed_Potato"?92:78;
    const double Factor=Stage==0?.39:Stage==1?.72:1.;
    const auto Bounds=Mesh->GetBoundingBox();
    const double Scale=Span*Factor/FMath::Max(1.,Bounds.GetSize().X);
    FRandomStream Random(91+Bed->BedID);
    TArray<FTransform> Instances;
    // This grid dresses a single interactive bed. Keep the planting footprint
    // and all six plots while drawing fewer repeated plant meshes in stereo.
    constexpr int Step = PLATFORM_ANDROID ? 2 : 1;
    for (int I=-7;I<=7;I+=Step) for (int J=0;J<(Tall?17:20);J+=Step)
    {
        const double Size=Scale*Random.FRandRange(.91f,1.05f);
        FVector Q=P(I*85+Random.FRandRange(-5,5),-760+J*(Tall?95:80)+Random.FRandRange(-6,6),
                    19-Bounds.Min.Z*Size);
        Instances.Emplace(FRotator(0,Random.FRandRange(0,360),0),Q,FVector(Size));
    }
    Rows->AddInstances(Instances,false,false,false);
}

static void Fields(UWorld* World)
{
    for (TActorIterator<APlantBed> It(World);It;++It)
    {
        APlantBed* Bed=*It;
        const int ID=Bed->BedID;
        if (ID<0 || ID>=6) continue;
        const int Sign=(ID%2)?1:-1;
        const int E=Sign*1210,N=-1150-(ID/2)*2200;
        Bed->SetActorLocationAndRotation(P(E,N,0),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
        Bed->Tags.Add("ProductionField");
        auto* Box=Bed->FindComponentByClass<UBoxComponent>();
        Box->SetBoxExtent(FVector(HalfLength,HalfWidth,42));
        Box->SetRelativeLocation(FVector(0,0,38));
        UStaticMesh* Crop=nullptr;
        TArray<UStaticMeshComponent*> Parts;
        Bed->GetComponents(Parts);
        for (auto* Part:Parts)
        {
            if (Part->GetFName()=="CropMesh") Crop=Part->GetStaticMesh();
            Part->SetVisibility(false);
        }
        auto* Rows=NewObject<UInstancedStaticMeshComponent>(Bed,TEXT("FieldRows"));
        Rows->SetupAttachment(Bed->GetRootComponent());
        Rows->SetVisibleInRayTracing(false);
        Rows->SetCastShadow(false);
        Rows->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Rows->SetCanEverAffectNavigation(false);
        Rows->RegisterComponent();
        Refresh(Bed,Crop);
        // Estate crops are already in the ground. Research is still needed to sow subsequent batches.
        if (ID>=2 && !Bed->CurrentPlant)
        {
            const FName StartRows[]={"Corn","Potato","Beet","Carrot"};
            Bed->PlantEstateCrop(StartRows[ID-2]);
        }
        FKit K(Assembly(World,P(E,N,0)));
        K.B("tilled",0,0,6,1330,1690,14);
        auto* Soil=K.Batch("tilled");
        for (int I=-7;I<=7;++I)
        {
            K.B("tilled",I*85,0,16,73,1660,13);
            K.B("rubber",I*85+33,0,24,3,1650,3);
        }
        FTimerHandle SoilTimer;
        World->GetTimerManager().SetTimer(SoilTimer,FTimerDelegate::CreateWeakLambda(Bed,
            [Bed,Surface=TWeakObjectPtr<UInstancedStaticMeshComponent>(Soil),Last=-1]() mutable
            {
                const int Wet=Bed->GetMoisture()>30?1:0;
                if (Surface.IsValid() && Wet!=Last)
                {
                    Surface->SetMaterial(0,Finish(Wet?TEXT("moist"):TEXT("tilled")));
                    Last=Wet;
                }
            }),.5f,true,0.f);

        for (int S:{-1,1})
        {
            K.B("concrete",0,845*S,14,1350,16,32);
            K.B("concrete",S*667,0,14,16,1688,32);
            for (int J=-4;J<=4;++J)
                K.B("rust",S*666,J*200,38,9,10,76);
            K.B("wood",S*666,0,65,8,1650,9);
            K.B("brass",S*666,0,39,6,1650,5);
        }
        // Walkable channels and three narrow bridges per plot.
        const int U=-Sign*739;
        K.B("channel",U,0,5,105,1680,7);
        K.B("glass",U,0,11,104,1680,3);
        for (int Side:{-1,1}) K.B("concrete",U+Side*58,0,11,12,1700,22);
        for (int V:{-760,0,760})
        {
            K.B("tread",U,V,24,153,123,7);
            K.C("brass",U+Sign*49,V,47,6,50);
            K.C("oxblood",U+Sign*49,V,72,19,5);
            K.B("dark",U-Sign*54,V,59,14,14,79);
            K.B("warm",U-Sign*54,V,101,26,26,10);
            K.B("steel",U-Sign*54,V,111,37,37,8);
            if (V) K.Light(U-Sign*80,V,145,4550,532);
        }
    }
}

// All dimensions in cm. Local origins at room centres; +N is inward from front door.
struct FRoom : FKit
{
    FRoom(UWorld* W,int E,int N,int Z=0):FKit(Assembly(W,P(E,N,Z))) {}
    void Portal(int E,int N,int Half,int H,const char* Mat,int Gap=105,
                FIntRect Opening=FIntRect(0,0,0,0))
    {
        for(int D:{-1,1})
        {
            auto Wall=[&](int Left,int Right,int Base,int Top)
            {
                B(Mat,E+D*(Left+Right)*.5,N,(Base+Top)*.5,Right-Left,22,Top-Base,true);
            };
            if(Opening.Width()>0)
            {
                Wall(Gap,Opening.Min.X,0,H);
                Wall(Opening.Max.X,Half,0,H);
                Wall(Opening.Min.X,Opening.Max.X,0,Opening.Min.Y);
                Wall(Opening.Min.X,Opening.Max.X,Opening.Max.Y,H);
            }
            else Wall(Gap,Half,0,H);
            B("steel",E+D*Gap,N,130,12,32,260,true);
            B("brass",E+D*Gap,N-17,123,11,3,47);
        }
        B(Mat,E,N,(H+260)*.5,2*Gap,22,H-260,true);
        B("steel",E,N,261,2*Gap+16,31,10);
        B("warm",E,N-23,277,75,11,7);
        B("tread",E,N,4,2*Gap,52,6);
    }
    void Lamp(int E,int N,int Z,int Power=14000)
    {
        B("dark",E,N,Z,125,26,9);
        B("warm",E,N,Z-6,113,21,5);
        Light(E,N,Z-30,Power,650);
    }
    void Desk(int E,int N,int W,bool WindowTrim=false)
    {
        B("wood",E,N,88,W,82,10,true);
        // One stocked drawer per pedestal. Local rolls do not affect the crops
        // or change when other buildings are added to the farm.
        const FRandomStream Stock(E*2753+N);
        for(int S:{-1,1})
        {
            B("steel",E+S*(W/2-23),N,44,41,74,84,true);
            const int Filled=Stock.RandRange(0,3);
            constexpr ECitySupply Goods[]={ECitySupply::Crackers,ECitySupply::Apple,ECitySupply::Crackers,
                ECitySupply::Apple,ECitySupply::Ammo556,ECitySupply::Medkit};
            const auto Kind=Goods[Stock.RandRange(0,UE_ARRAY_COUNT(Goods)-1)];
            for(int I=0;I<4;++I)
            {
                // The wooden fronts in SM_Lodge sit slightly proud of the steel pedestal.
                const FVector Front=WindowTrim ? P(E+S*111,N-51,17+19*I) : P(E+S*(W/2-23),N-39,14+19*I);
                Storage(Front,0,FVector2D(WindowTrim?40:38,17),false,Kind,
                    I==Filled ? (Kind==ECitySupply::Ammo556?6:1) : 0);
            }
        }
        B("paper",E,N-11,94,42,32,1,false,FRotator(0,12,0));
        C("dark",E-57,N,96,12,5);
        Beam("steel",P(E-57,N,98),P(E-72,N,148),4);
        Beam("steel",P(E-72,N,148),P(E-43,N-10,156),4);
        C("rust",E-43,N-10,153,14,11);
        C("warm",E-43,N-10,146,12,4);
        Light(E-43,N-12,136,1850,176);
    }
    // The two banks under each monitor in Tools/Farmstead/east.py::station.
    void TerminalDrawers(int E,int N,bool Medical=false)
    {
        const FRandomStream Stock(int32(GetTypeHash(Owner->GetActorLocation()+P(E,N,0))));
        const int Filled=Stock.RandRange(0,Medical?23:11);
        const auto Kind=Medical ? ECitySupply::Medkit : Stock.RandBool()?ECitySupply::Crackers:ECitySupply::Apple;
        for(int S:{-1,1}) for(int I=0;I<3;++I)
            Storage(P(E+S*36,N-41,24+24*I),0,FVector2D(69,22),false,Kind,
                (S<0?0:3)+I==Filled ? 1 : 0);
    }
    void Rack(int E,int N,int W,int Levels,bool Clinic=false)
    {
        for(int S:{-1,1}) for(int T:{-1,1}) B("steel",E+S*W/2,N+T*29,Levels*28,6,7,Levels*56,true);
        for(int I=0;I<Levels;++I)
        {
            int H=10+I*56;
            B("wood",E,N,H,W,63,6,true);
            B("rust",E,N-32,H,W,4,8);
            for(int J=0;J<W/54;++J)
            {
                int X=E-W/2+29+54*J;
                if(Clinic || (J+I)%3==0)
                {
                    for(int D:{-1,1})
                    {
                        C(Clinic?"bone":"olive",X+D*11,N-6,H+18,10,30);
                        C("rust",X+D*11,N-6,H+34,10,4);
                        B("paper",X+D*11,N-16,H+19,13,2,11);
                    }
                }
                else
                {
                    B((J+I)%2?"painted":"canvas",X,N,H+20,48,49,34);
                    B("dark",X,N,H+34,49,51,5);
                    B("paper",X,N-25,H+20,23,2,10);
                }
            }
        }
    }
    void Bed(int E,int N,int Z,bool Medical)
    {
        B("steel",E,N,Z+34,114,214,12,true);
        B("bone",E,N,Z+51,111,209,22,true);
        B(Medical?"cell":"olive",E,N-29,Z+63,112,153,7);
        B("paper",E,N+72,Z+67,77,41,14);
        for(int D:{-1,1}) for(int T:{-1,1}) B("dark",E+D*54,N+T*102,Z+43,6,6,85,true);
        for(int D:{-1,1}) B("brass",E,N+D*102,Z+78,108,5,5);
    }
    void Board(int E,int N,int Z)
    {
        B("rust",E,N,Z,181,9,108);
        B("canvas",E,N-6,Z,169,4,99);
        for(int I=0;I<5;++I)
        {
            int X=E-62+I*31,H=Z+(I%2?17:-16);
            B("paper",X,N-10,H,26,2,38,false,FRotator(0,0,I*5-11));
            B("oxblood",X,N-12,H+13,4,3,4);
        }
    }
};

static void Porch(FKit& A,int Type)
{
    // Windward gable, standing seams on the uncovered roof, and a return
    // from each eaves trough to the wall. Keep the west solar bank clear.
    A.B("dark",0,0,529,36,1042,15);
    for(int Y=-440;Y<=440;Y+=176)
        A.Beam("steel",P(12,Y,540),P(447,Y,373),6,7);
    A.C("dark",233,233,612,32,12);
    A.C("steel",233,233,634,20,26);
    A.C("zinc",233,233,649,43,8);
    for(int D:{-1,1})
    {
        A.Beam("dark",P(0,-519,528),P(D*447,-519,357),14,24);
        A.Beam("rust",P(0,-529,528),P(D*447,-529,357),6,8);
        A.B("steel",D*452,0,351,17,1032,17);
        A.Beam("zinc",P(D*452,-371,352),P(D*430,-371,313),11);
        A.B("zinc",D*430,-371,176,11,11,275);
        for(int Z:{59,196,298}) A.B("dark",D*426,-371,Z,24,21,8);
        A.B("steel",D*423,0,113,26,456,10);
        A.B("wood",D*427,0,252,29,463,14);
        A.B("zinc",D*267,-491,114,204,39,10);
        A.B("rust",D*223,-660,31,20,20,49);
        A.Beam("steel",P(D*223,-660,214),P(D*223,-576,304),9);
        A.B("dark",D*122,-479,142,15,18,278);
        for(int Z:{37,212}) A.B("brass",D*122,-490,Z,9,6,9);
    }
    A.B("steel",0,-676,278,485,13,14);
    for(int I=-5;I<=5;++I) A.Beam("rust",P(I*46,-476,342),P(I*46,-674,289),5);
    if(Type==2)
    {
        // Large clinic marker above the canopy, visible over the field.
        A.B("bone",0,-477,422,115,12,115);
        A.B("painted",0,-485,422,95,6,31);
        A.B("painted",0,-486,422,31,6,95);
    }
    else if(Type==1)
    {
        for(int D:{-1,1}) A.Louvres(D*82,-479,408,129,4);
    }
    else
    {
        A.Louvres(0,-479,416,116,5);
        for(int D:{-1,1})
        {
            A.B("wood",D*390,-485,185,36,18,140);
            for(int Z:{135,232}) A.B("rust",D*390,-498,Z,38,9,11);
        }
    }
}

static void Lodge(UWorld* W,int N,int Type)
{
    FRoom A(W,3070,N);
    Porch(A,Type);
    A.Portal(0,-462,420,376,"wood",105,FIntRect(175,123,359,249));
    if(Type!=0) A.B("wood",0,460,185,840,22,380,true);
    for(int J=-11;J<=11;++J) A.B("wood",J*36,0,1,35,910,9,true);
    for(int D:{-1,1})
    {
        A.B("concrete_dark",D*419,0,32,26,934,70,true);
        A.B("wood",D*410,0,92,20,913,64,true);
        A.B("wood",D*410,0,305,20,913,139,true);
        for(int S:{-1,1}) A.B("wood",D*410,S*336,180,20,246,117,true);
        A.Sash(P(D*408,0,180),P(0,432,0),P(0,0,116),6,2,true,"steel",6,25);
        A.B("zinc",D*215,0,446,491,1030,26,true,FRotator(0,0,D*21));
        for(int S:{-1,1})
        {
            A.B("wood",0,S*460,406,590,21,86);
            A.B("wood",0,S*460,467,304,21,52);
            A.B("steel",D*408,S*460,188,24,29,376);
        }
        A.Window(D*267,-469,186,184,126,3,2);
        A.C("dark",D*223,-660,142,7,284,true);
    }
    for(int I=-2;I<=2;++I) A.B("dark",0,I*201,366,820,14,19);
    A.B("oxblood",0,-560,311,480,240,13,false,FRotator(15,0,0));
    A.C("steel",233,233,525,27,199);
    A.Solar(-215,0,474,333,650,-21);
    A.Light(0,-542,229,3650,536);
    A.Crate(-329,-589,0);
    A.Lamp(0,22,350,22000);
    A.Desk(0,388,258,Type==0);
    if(Type!=0) A.Board(0,436,190);
    A.Rack(-259,404,213,4,Type==2);
    if(Type!=0)
    {
        A.B("rust",0,0,7,325,376,2);
        for(int S:{-1,1}) A.B("canvas",S*145,0,8.4,6,345,1);
    }
    if(Type==0)
    {
        // A window above the writing desk looks out over the next porch.
        A.B("wood",0,460,57,840,22,116,true);
        A.B("wood",0,460,324,840,22,112,true);
        A.Sash(P(0,460,191),P(344,0,0),P(0,0,154),3,2,true,"wood",8,27);
        for(int D:{-1,1}) A.B("wood",D*296,460,191,248,22,154,true);
        A.B("wood",0,460,369,840,24,20);
        A.B("brass",0,437,287,388,7,7);
        for(int I=0;I<7;++I)
        {
            A.B(I%2?"bone":"rust",-159+I*10,430,194,12,8,166);
            A.B("wood",51+I*10,403,111,9,24,35-I*2);
        }
        // High-detail joinery and cloth share the same room pivot as the collision furniture.
        auto* Props=NewObject<UStaticMeshComponent>(A.Owner);
        Props->SetupAttachment(A.Owner->GetRootComponent());
        Props->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/0_/Farmstead/SM_Lodge.SM_Lodge")));
        Props->SetCollisionProfileName(TEXT("NoCollision"));
        Props->SetCanEverAffectNavigation(false);
        Props->SetGenerateOverlapEvents(false);
        Props->SetVisibleInRayTracing(false);
        Props->RegisterComponent();
        A.B("dark",0,299,47,52,48,7,true);
        A.Light(-246,-14,195,7200,344);
        A.Light(0,346,205,5400,267);
        A.Light(295,-166,231,6200,358);
        A.Light(-317,-260,167,2350,268);
        A.C("dark",316,377,289,2,185);
        A.C("rust",316,377,195,25,29);
        A.C("warm",316,377,179,22,5);
        A.Light(316,377,164,4800,225);
        for(int I=0;I<4;++I)
        {
            A.B("brass",388,43*I-36,194,7,38,48);
            A.B("paper",383,43*I-36,194,4,30,40);
        }
        A.Bed(305,301,6,false);
        A.Desk(-271,-245,205);
        // The galley cupboard doors face the table on the other side of the stove.
        for(int X:{-343,-199})
            A.Storage(P(X,-189,47),180,FVector2D(56,76),true,X==-343?ECitySupply::Water:ECitySupply::Rice,1);
        A.C("wood",-246,-14,80,74,10,true);
        A.C("steel",-246,-14,41,15,76,true);
        for(int D:{-1,1}) A.C("wood",-246,D*112-14,28,27,47,true);
        A.Crate(294,122,5);
        A.B("wood",294,122,111,74,66,31);
        A.C("dark",293,122,129,27,3);
        A.C("rust",293,122,132,8,3);
        A.Rack(278,-371,180,3);
    }
    else if(Type==1)
    {
        for(int D:{-1,1})
        {
            for(int H:{6,146}) A.Bed(D*315,78,H,false);
            for(int I=0;I<6;++I) A.B("brass",D*315,-31,32+I*24,61,7,6);
            A.Rack(D*255,-360,217,4);
        }
    }
    else
    {
        for(int D:{-1,1})
        {
            A.Bed(D*311,61,5,true);
            A.C("steel",D*234,161,113,4,217);
            A.B("glass",D*234,161,188,24,12,42);
            A.Rack(D*277,-333,182,4,true);
        }
        for(int D:{0,1}) A.B("bone",284,-483,179,D?20:85,8,D?85:20);
        A.B("rust",284,-480,179,104,6,104);
    }
}
static void Salvage(UWorld* W)
{
    FRoom A(W,-3030,-912);
    // Rolled-up loading shutter and upper ventilation band on the workshop.
    A.B("dark",0,-948,367,456,26,169);
    for(int I=0;I<10;++I) A.B("zinc",0,-966,295+I*16,427,12,10);
    A.B("rust",0,-969,465,490,67,54);
    for(int D:{-1,1})
    {
        A.B("steel",D*228,-952,224,23,29,431);
        for(int J=0;J<5;++J)
            A.B("straw",D*228,-971,44+J*32,24,6,12,false,FRotator(0,0,-28*D));
        A.Louvres(D*495,-944,387,343,8);
        for(int I=0;I<4;++I) A.B("steel",D*(288+I*138),-944,140,9,18,267);
        A.B("rust",D*720,-948,250,21,22,489);
    }
    A.B("dark",0,-943,518,1551,26,25);
    for(int S:{-1,1})
    {
        A.Beam("rust",P(0,-992,732),P(S*818,-992,513),16,24);
        A.Beam("steel",P(S*385,-946,521),P(S*149,-946,674),16);
        A.Beam("steel",P(S*389,-954,519),P(S*389,-954,612),14);
        A.Beam("rust",P(1009,S*420,240),P(820,S*420,390),15);
    }
    A.B("dark",0,-945,604,19,32,183);
    A.Portal(0,-927,775,523,"painted",210);
    A.Portal(0,927,775,523,"painted",157);
    A.B("painted",-765,0,257,22,1850,532,true);
    A.B("concrete_dark",0,0,0,1540,1860,10,true);
    for(int S:{-1,1})
    {
        A.B("painted",762,S*669,257,23,524,531,true);
        A.B("steel",762,0,463,28,843,125,true);
        A.B("steel",S*177,0,6,8,1840,2);
        A.B("chalk",S*201,0,6,5,1810,2);
        A.Rack(S*447,870,419,6);
        for(int I=-2;I<=2;++I)
        {
            A.B("steel",S*749,I*434,263,26,24,532);
            A.Beam("steel",P(S*750,I*434,455),P(S*501,I*434,526),13);
        }
        A.Lamp(0,S*475,424,35000);
    }
    // Low service bench and racked tools flank the through lane.
    A.B("steel",-684,-482,47,116,629,87,true);
    A.B("wood",-678,-482,96,141,645,12,true);
    A.B("dark",-736,-482,201,20,630,191);
    for(int I=-6;I<=6;++I)
    {
        int N=-482+I*44;
        A.B("zinc",-720,N,215,9,8,68+I*4);
        A.B("brass",-718,N,245+I*2,9,27,13);
        A.B("rust",-717,N,183-I*2,11,12,23);
        A.B("chalk",-241,N,7,54,10,2,false,FRotator(0,35,0));
    }
    A.B("steel",-701,-482,312,104,653,11);
    A.B("warm",-662,-482,304,11,568,6);
    A.Light(-604,-510,254,13500,512);
    for(int N:{-762,-683,-330})
    {
        A.C("oxblood",-682,N,126,24,46);
        A.C("zinc",-682,N,151,23,6);
    }
    A.B("canvas",880,0,377,317,927,9,false,FRotator(0,0,15));
    for(int J:{-420,420}) A.C("rust",1010,J,174,7,348,true);
    for(int I=-2;I<=2;++I) A.B("steel",0,I*434,520,1510,23,24);
    for(int X:{-623,90})
    {
        A.B("chalk",X,24,209,35,48,416,true);
        for(int I=0;I<4;++I) A.B("dark",X,24,31+I*30,37,49,15);
    }
    A.B("straw",-266,24,414,821,61,63,true);
    A.B("rust",-321,24,366,120,79,48);
    for(int D:{-1,1}) A.C("steel",-321+D*11,24,295,3,106);
    A.C("brass",-321,24,235,25,26);
    A.B("wood",-329,24,49,203,138,23,true);
    for(int D:{-1,1}) for(int T:{-1,1}) A.C("rubber",-329+D*84,24+T*53,23,18,40);
    A.B("dark",-325,24,111,150,68,72,true);
    A.Desk(-470,553,422);
    A.B("dark",-470,607,213,441,17,205,true);
    for(int I=0;I<12;++I)
    {
        int X=-639+I*30;
        A.B("zinc",X,592,210,5,6,51+I*5);
        A.B("brass",X,592,237+I*2,15,6,17);
    }
    A.Lamp(-451,456,323);
    for(int I=0;I<5;++I) A.Crate(-645,-750+I*118,6);
    // The tied-down crates cover the old tool fronts. The north end of
    // the bench has 64 cm free for a working bank of four drawers.
    for(int I=0;I<4;++I)
        A.Storage(P(-623,-200,17+19*I),-90,FVector2D(52,17),false,ECitySupply::Ammo556,I==2?6:0);
    A.Rack(499,-387,367,4);
    A.Desk(476,572,354);
    A.Board(452,643,203);
}

static void Museum(UWorld* W)
{
    FRoom A(W,-620,3640);
    A.Portal(0,-815,1080,604,"concrete",152,FIntRect(354,380,958,522));
    // A riveted entrance hood carries a relief of the bridge in the gallery.
    // Restrict all projecting parts to the central bay, west of the stairs.
    A.B("steel",0,-875,319,486,121,18);
    A.B("rust",0,-937,318,490,11,29);
    A.B("slate",0,-835,449,518,16,192);
    A.B("brass",0,-852,421,470,10,7);
    for(int D:{-1,1})
    {
        A.Beam("dark",P(D*220,-831,403),P(D*220,-928,322),11);
        A.B("concrete_dark",D*182,-836,148,39,23,295);
        A.B("oxblood",D*182,-851,209,41,8,52);
        for(int J=0;J<6;++J) A.B("zinc",D*(32+J*35),-946,319,6,8,6);
        A.B("bone",D*102,-854,451,19,10,104);
        A.Beam("brass",P(D*102,-855,503),P(D*232,-855,421),6);
        for(int J=0;J<6;++J)
        {
            A.Beam("brass",P(D*J*17,-855,439+J*J*1.78),
                   P(D*(J+1)*17,-855,439+(J+1)*(J+1)*1.78),6);
            if(J>0) A.B("zinc",D*J*17,-851,430+J*J*.89,4,7,18+J*J*1.78);
        }
        A.B("rust",D*685,-835,99,763,16,30);
        for(int J=0;J<4;++J) A.B("steel",D*(465+J*155),-836,269,10,22,87);
    }
    A.B("concrete_dark",0,0,0,2160,1630,10,true);
    A.B("concrete",0,807,296,2160,24,602,true);
    A.B("concrete",0,0,592,2160,1630,24,true);
    for(int S:{-1,1})
    {
        A.B("concrete",S*1068,0,296,24,1630,602,true);
        A.B("oxblood",S*1054,0,271,8,1630,42);
        A.B("rust",S*730,-836,342,540,171,17,false,FRotator(11,0,0));
        A.Window(S*656,-822,451,604,142,9,2);
        A.Lamp(S*621,0,397,32000);
        for(int T:{-1,1})
        {
            A.B("concrete_dark",S*544,T*487,289,61,62,590,true);
            A.B("oxblood",S*544,T*487,301,65,67,49);
            A.B("steel",0,T*487,545,2150,42,54);
        }
        A.B("chalk",S*374,0,6,5,573,1);
        A.B("chalk",0,S*287,6,749,5,1);
    }
    A.Light(0,-765,230,11000,520);
    A.Lamp(0,0,400,35000);
    A.B("wood",0,0,53,556,247,97,true);
    A.B("cell",0,0,103,562,251,7);
    A.B("glass",0,0,193,566,253,178,true);
    A.B("steel",0,0,283,568,255,6);
    for(int S:{-1,1}) for(int T:{-1,1}) A.B("brass",S*280,T*124,192,6,6,185);
    for(int I=-2;I<=2;++I)
    {
        int X=I*351;
        A.B("wood",X,716,57,318,134,104,true);
        A.B("glass",X,716,209,317,134,204,true);
        A.B("steel",X,716,316,326,147,12);
        A.Lamp(X,665,303,5500);
        A.B("paper",X,642,91,80,3,22);
    }
    for(int I=0;I<6;++I) A.B("bone",0,708,124+I*24,99-I*15,87-I*14,26);
    A.C("brass",0,708,269,3,44);
    A.B("rust",351,703,150,120,74,80);
    for(int S:{-1,1}) A.B("bone",351+S*41,703,150,12,78,83);
    for(int J=-3;J<=3;++J) A.B("brass",-351+J*21,706,140-J*J*2,20,83,61-J*J*4,false,FRotator(0,0,J*11));
    for(int D:{-1,1})
    {
        A.B("zinc",-1021,D*75,166,41,144,318,true);
        A.B("cell",-998,D*75,219,9,115,138);
        A.B("rust",-996,D*75,77,14,144,21);
    }
    // Recovered station clock, fixed above the west-side subway doors.
    for(int I=0;I<2;++I)
    {
        double Size=I?1.38:1.56;
        A.Batch(I?TEXT("bone"):TEXT("brass"),true)->AddInstance(
            FTransform(FRotator(0,0,90),P(-1043+I*10,0,421),FVector(Size,Size,.12)));
    }
    for(int I=0;I<12;++I)
    {
        double Angle=I*PI/6;
        A.B("dark",-1024,55*FMath::Sin(Angle),421+55*FMath::Cos(Angle),4,5,13,false,FRotator(-I*30,0,0));
    }
    A.Beam("dark",P(-1019,0,421),P(-1019,31,453),6);
    A.Beam("dark",P(-1019,0,421),P(-1019,-24,439),8);
    A.Light(-899,0,406,11000,355);
    // Match the archive fronts in SM_Vault. The top drawers are above eye level.
    for(int D:{-1,1}) for(int I=0;I<6;++I) for(int J=0;J<4;++J)
        A.Storage(P(D*(347+I*107),622,57+J*66),0,FVector2D(91,54),false,
            D<0?ECitySupply::CarrotSeed:ECitySupply::CabbageSeed,(I==4 && J==1)?1:0);
    A.Desk(762,-245,317);
    A.Board(758,-187,179);
}
static UStaticMeshComponent* Detail(UWorld* W,const TCHAR* Name,int E=0,int N=0,int Z=0,int Range=0)
{
    const FString Path=FString::Printf(TEXT("/Game/0_/Farmstead/SM_%s.SM_%s"),Name,Name);
    auto* Mesh=LoadObject<UStaticMesh>(nullptr,*Path);
    if (!ensure(Mesh)) return nullptr;
    auto* Owner=Assembly(W,P(E,N,Z));
    if (FCString::Strcmp(Name,TEXT("Joy"))==0) Owner->Tags.Add("FarmClinic");
    auto* Part=NewObject<UStaticMeshComponent>(Owner);
    Part->SetupAttachment(Owner->GetRootComponent());
    Part->SetStaticMesh(Mesh);
    if (FCString::Strcmp(Name,TEXT("Citadel"))==0)
    {
        for(int I=0;I<Mesh->GetStaticMaterials().Num();++I)
        {
            auto* Mat=Mesh->GetMaterial(I);
            if(!Mat) continue;
            if(Mat->GetFName()=="M_porcelain") Part->SetMaterial(I,Finish(TEXT("alloy")));
            if(Mat->GetFName()=="M_hazard") Part->SetMaterial(I,Finish(TEXT("gilt")));
        }
    }
    Part->SetCollisionProfileName(TEXT("NoCollision"));
    Part->SetCanEverAffectNavigation(false);
    Part->SetGenerateOverlapEvents(false);
    Part->SetVisibleInRayTracing(false);
    if (Range)
    {
        Part->SetCullDistance(PLATFORM_ANDROID ? FMath::Min(Range, 2400) : Range);
        // Keep the structural shell in Lumen. Fine dressing still receives light and casts direct shadows.
        Part->SetAffectDistanceFieldLighting(false);
    }
    Part->RegisterComponent();
    return Part;
}

static void CampusFittings(UWorld* W)
{
    Detail(W,TEXT("Vault"),-620,3640,0,4600);
    Detail(W,TEXT("Aegis"));
    Detail(W,TEXT("Cloister"));
    Detail(W,TEXT("Regalia"));
    Detail(W,TEXT("EastRelay"),3070,-450);
    Detail(W,TEXT("EastHab"),3070,-2460);
    Detail(W,TEXT("EastMedic"),3070,-4540);
    Detail(W,TEXT("Works"),-3030,-912);
    for(int E:{-3420,-2560}) Detail(W,TEXT("Aqueduct"),E,-4060,0,8500);
    Detail(W,TEXT("Foundry"),-3030,-912,0,7500);
    Detail(W,TEXT("Atlas"),0,2950,2520,6200);
    Detail(W,TEXT("Botany"),2590,-7650,13,5800);
    Detail(W,TEXT("LabFit"),2590,-7650,13,5200);
    Detail(W,TEXT("Forge"),-3030,-912,0,7200);
    Detail(W,TEXT("Hydro"));
    Detail(W,TEXT("Habitat"),3070,-2460,0,6700);
    for (int E:{-3420,-2560}) Detail(W,TEXT("Glassworks"),E,-4060,0,7300);
    FKit K(Assembly(W));
    for(int D:{-1,1})
    {
        K.B("dark",D*864,-9110,413,825,392,820,true);
        K.Light(D*409,-9470,233,9700,490);
        K.Light(D*1105,-9620,137,18500,585);
        K.Light(D*429,-8790,205,8600,468);
    }
}

static void Command(UWorld* W)
{
    Detail(W,TEXT("Citadel"));
    Detail(W,TEXT("BridgeFit"),0,2950,2520,6600);
    Detail(W,TEXT("Relief"),0,3750,2520,5200);
    FKit K(Assembly(W));
    K.B("steel",0,3700,2498,3600,1500,44,true);
    K.B("dark",0,3700,3020,3600,1500,40,true);
    for(int D:{-1,1})
    {
        K.B("painted",D*955,4450,2760,1690,25,480,true);
        K.B("painted",D*1800,3700,2760,25,1500,480,true);
    }
    K.B("steel",0,4450,2920,220,25,160,true);
    K.B("warm",0,4450,2834,190,32,10);
    K.B("steel",0,2950,2549,3600,28,58,true);
    K.Sash(P(0,2950,2789),P(2080,0,0),P(0,0,422),8,3,true,"steel",7,15);
    for (int D:{-1,1})
    {
        K.B("dark",D*1420,2950,2760,760,22,480,true);
        K.B("steel",D*534,2950,2789,16,31,422,true,FRotator(0,0,D*9));
        K.B("dark",D*1230,3120,2640,550,177,240,true);
        // The service cabinets on the raised command deck face north.
        for(int I=0;I<4;++I)
            K.Storage(P(D*(985+157*I),2950+284,2520+46),180,FVector2D(121,49),false,
                ECitySupply::Ammo556,I==1?6:0);
        K.Light(D*520,3290,2865,19200,724);
        K.Light(D*1040,4110,2850,17000,770);
        K.Light(D*425,3000,1720,32000,800);
    }
    K.Light(0,3750,2895,24500,660,FLinearColor(1,.87f,.74f));
    K.Light(0,4120,2725,9200,507,FLinearColor(.85f,.91f,1));
    for (int D:{-1,1})
    {
        K.Light(D*1070,3480,2770,34400,735,FLinearColor(1,.82f,.68f));
        K.Light(D*440,3260,2720,7200,410,FLinearColor(.43f,.83f,1));
        K.Light(D*1160,2550,1690,98000,1050,FLinearColor(1,.82f,.67f));
        for (int I=0;I<6;++I)
            K.B("dark",D*819,3376-I*42,2528+I*9,186,42,16+I*18,true);
        K.B("dark",D*819,3085,2570,186,156,102,true);
    }
    K.B("dark",0,3750,2561,482,263,79,true);
    K.B("dark",0,3120,2555,1360,82,68,true);
    for (int Bay:{-475,0,475}) for (int Side:{-1,1})
        K.B("dark",Bay+Side*97,3234,2566,54,49,9,true);
    K.B("onyx",0,4450,2680,220,26,320,true);
    K.B("gilt",0,4434,2670,12,7,300);
}

static const FVector Lower=P(-620,3210,6), Upper=P(0,4180,2520);
static void Lift(UWorld* W,FVector At,bool Up,bool IsEast=false,bool Research=false)
{
    auto* Owner=Assembly(W,At);
    if(Research) Owner->SetActorRotation(FRotator(0,90,0));
    const FName StopTag=IsEast?"EastLift":Up?"KeepUp":"KeepDown";
    Owner->Tags.Add(StopTag);
    FKit K(Owner);
    K.C("onyx",0,0,1,144,4);
    K.C("nickel",0,0,3,124,2);
    K.C("tread",0,0,5,111,3);
    for(int I=0;I<48;++I)
    {
        const double A=I*PI/24;
        K.B(I%4?"phosphor":"honey",131*FMath::Sin(A),131*FMath::Cos(A),5,14,9,3,false,FRotator(0,I*7.5,0));
        K.B("gilt",110*FMath::Sin(A),110*FMath::Cos(A),7,6,11,2,false,FRotator(0,I*7.5,0));
    }
    for(int D:{-1,1})
    {
        K.B("alloy",D*134,74,134,25,35,268);
        K.B("phosphor",D*134,55,142,5,4,186);
        K.Beam("nickel",P(D*134,74,243),P(D*95,74,285),21);
        for(int I=-1;I<=1;++I)
            K.Beam("phosphor",P(0,38*I+(Up?16:-16),8),P(D*38,38*I,8),6);
    }
    K.B("onyx",0,74,277,202,26,42);
    auto* Sign=NewObject<UTextRenderComponent>(Owner);
    Sign->ComponentTags.Add("FarmLiftSign");
    Sign->ComponentTags.Add(StopTag);
    Sign->SetupAttachment(Owner->GetRootComponent());
    Sign->SetRelativeLocationAndRotation(P(0,59,278),FRotator(0,180,0));
    Sign->SetHorizontalAlignment(EHTA_Center);
    Sign->SetVerticalAlignment(EVRTA_TextCenter);
    Sign->SetWorldSize(19);
    Sign->SetText(FText::FromString(IsEast?TEXT("[E] SELECT FLOOR"):Up?TEXT("[E]  COMMAND  /  UP"):TEXT("[E]  LOBBY  /  DOWN")));
    Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Sign->RegisterComponent();
    K.Light(0,12,195,6500,318,FLinearColor(.28f,.85f,1));
}

// Only look for a marker after the spatial checks succeed. The same coordinates
// also exist in the classic farm, which has no stations.
static bool HasLift(UWorld* World, FName Tag, const FVector& At)
{
    // The open VR panel polls the same stop each frame. Revalidate the marker
    // across travel and PIE worlds, and never cache a miss during construction.
    static TWeakObjectPtr<AActor> LastLift;
    if (const auto* Lift = LastLift.Get(); Lift && Lift->GetWorld() == World &&
        Lift->ActorHasTag(Tag) && Lift->GetActorLocation().Equals(At,2.)) return true;
    for (TActorIterator<AActor> It(World); It; ++It)
        if (It->ActorHasTag(Tag) && It->GetActorLocation().Equals(At,2.))
        {
            LastLift = *It;
            return true;
        }
    return false;
}

FStation FindStation(APawn* Pawn)
{
    const auto* Character = Cast<ACharacter>(Pawn);
    if (!IsValid(Character) || !Character->GetWorld()) return {};
    const FVector Feet = Character->GetActorLocation() -
        FVector(0,0,Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
    UWorld* World = Character->GetWorld();
    const bool Up = Feet.Z < 120.;
    const FVector& Stop = Up ? Lower : Upper;
    if (FMath::Abs(Feet.Z-Stop.Z) <= 60. && FVector::DistSquared2D(Feet,Stop) <= FMath::Square(153.) &&
        HasLift(World,Up ? "KeepUp" : "KeepDown",Stop))
        return {Up ? EStation::KeepUp : EStation::KeepDown, nullptr, Up ? 0 : 1};

    for (const auto& Building : East)
        for (int32 Floor = 0; Floor < Building.Floors; ++Floor)
        {
            const FVector Pad = Building.Pad(Floor);
            const FVector Delta = Feet-Pad;
            if (FMath::Abs(Delta.Z) > 57.) continue;
            const bool Clinic = Building.North == -4540 && Floor == 0 &&
                FMath::Abs(Delta.Y) <= 160. && Delta.X >= 211. && Delta.X <= 340.;
            if ((Clinic || Delta.SizeSquared2D() <= FMath::Square(146.)) && HasLift(World,"EastLift",Pad))
                return {Clinic ? EStation::Clinic : EStation::EastLift, &Building, Floor};
        }
    return {};
}

bool Travel(APawn* Pawn, const FStation& Expected, int32 Destination)
{
    auto* Character = Cast<ACharacter>(Pawn);
    if (!Character || !(FindStation(Character) == Expected)) return false;
    auto* PC = Cast<AFarmPlayerController>(Character->GetController());
    if (PC && (PC->IsDriving() || PC->IsJetpackActive() || PC->IsVaulting() || PC->IsIncapacitated())) return false;

    FVector Pad;
    FName Tag;
    if (Expected.Kind == EStation::EastLift)
    {
        if (!Expected.Building || Destination < 0 || Destination >= Expected.Building->Floors) return false;
        Pad = Expected.Building->Pad(Destination);
        Tag = "EastLift";
    }
    else if ((Expected.Kind == EStation::KeepUp && Destination == 1) ||
             (Expected.Kind == EStation::KeepDown && Destination == 0))
    {
        Pad = Destination ? Upper : Lower;
        Tag = Destination ? "KeepDown" : "KeepUp";
    }
    else return false;
    if (!HasLift(Character->GetWorld(),Tag,Pad)) return false;

    const bool bVR = PC && PC->IsFarmVR();
    const FRotator Facing = bVR ? Character->GetActorRotation() :
        FRotator(0, Expected.Kind == EStation::EastLift ? 0. : 180., 0);
    const FVector Dest = Pad + FVector(0,0,Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+9.);
    if (!Character->TeleportTo(Dest,Facing)) return false;
    Character->GetCharacterMovement()->StopMovementImmediately();
    if (!bVR && Character->GetController()) Character->GetController()->SetControlRotation(Facing);
    return true;
}

bool UseLift(APawn* Pawn)
{
    const auto Station = FindStation(Pawn);
    if (Station.Kind != EStation::KeepUp && Station.Kind != EStation::KeepDown) return false;
    // A blocked landing still consumes the E press so it cannot also operate the object behind it.
    Travel(Pawn,Station,1-Station.Floor);
    return true;
}

EClinicReply ClinicAction(APawn* Pawn, FName Action)
{
    if (FindStation(Pawn).Kind != EStation::Clinic) return EClinicReply::Invalid;
    if (Action == "Welcome") return EClinicReply::Welcome;
    if (Action == "Talk") return EClinicReply::Talk;
    if (Action == "Radio") return EClinicReply::Radio;
    if (Action == "Quiet") return EClinicReply::Quiet;
    if (Action != "Treat") return EClinicReply::Invalid;
    auto* Kit = Pawn->FindComponentByClass<UExpeditionLoadoutComponent>();
    if (!Kit) return EClinicReply::Busy;
    if (Kit->GetHealth() >= 100.f) return EClinicReply::Healthy;
    return Kit->ReceiveCare() ? EClinicReply::Treated : EClinicReply::Busy;
}

static void Utilities(UWorld* W)
{
    FRoom A(W,2570,3750);
    A.Portal(0,-795,764,563,"concrete");
    // Supply and return risers. Keep both gauges outside the clear opening.
    for(int S:{-1,1})
    {
        const int X=S*381;
        A.Louvres(X,-812,414,365,9);
        A.B("dark",X,-817,187,158,27,171);
        A.B("zinc",X,-838,193,144,18,140);
        A.Disc("steel",X,-853,213,46,17);
        A.Disc("bone",X,-864,213,39,8);
        A.Beam("dark",P(X,-870,213),P(X+24*S,-870,230),6);
        A.B("channel",X,-850,148,118,9,13);
        A.B("rust",X+S*218,-830,274,26,33,514);
        A.B("steel",X+S*143,-836,166,135,23,21);
        for(int H:{65,179,307,504}) A.B("zinc",X+S*218,-829,H,45,51,15);
    }
    A.B("concrete",0,784,277,1528,22,568,true);
    A.B("concrete",752,0,277,24,1590,568,true);
    A.B("painted",-752,0,277,24,1590,568,true);
    A.B("concrete",0,0,563,1528,1590,26,true);
    A.B("tread",0,0,1,1528,1590,8,true);
    A.Lamp(0,-250,379,33500);
    A.Lamp(0,450,380,32100);
    A.Desk(0,703,420);
    A.Board(0,757,190);
    for(int S:{-1,1})
    {
        A.Rack(S*471,-634,352,5);
        for(int I=0;I<3;++I)
        {
            int X=S*509,Y=-261+I*343;
            A.C(S<0?"olive":"zinc",X,Y,186,122,366,true);
            for(int H:{37,272,348}) A.C("dark",X,Y,H,126,14);
            A.C("rust",X,Y,426,16,154);
            A.B("channel",X-S*123,Y,154,13,14,174);
            A.B("warm",X-S*128,Y,124,9,8,96);
        }
        A.B("rust",S*509,62,500,29,1264,25);
    }
}

static void ArchLights(FKit& K,int E,int N,bool Fan)
{
    // Rectangular lights sit below the twelve chords of the arched truss.
    // Stepped tin closures fill the sloping heads without extending glass
    // beyond the arch or placing a breakable pane behind the fan housing.
    constexpr double X[]={0,107,185,261.63,320.43,357.39,370};
    constexpr double H[]={635,618,585.43,526.63,450,360.76,265};
    if(Fan)
    {
        K.Sash(P(E,N,318),P(214,0,0),P(0,0,106),2,1,true);
        K.Sash(P(E,N,601.5),P(214,0,0),P(0,0,33),2,1,true);
    }
    else K.Sash(P(E,N,441.5),P(214,0,0),P(0,0,353),2,3,true);
    for(int D:{-1,1})
    {
        for(int I=0;I<6;++I)
        {
            const double Width=X[I+1]-X[I],Top=H[I+1];
            if(I>0 && I<5)
                K.Sash(P(E+D*(X[I]+Width/2),N,(265+Top)/2),P(Width,0,0),
                       P(0,0,Top-265),1,Top>490?2:1,true,"steel",4,10);
            const int Count=FMath::CeilToInt((H[I]-Top)/10.);
            for(int J=0;J<Count;++J)
            {
                const double Span=Width*(1.-J/double(Count));
                const double Step=(H[I]-Top)/Count;
                K.B("steel",E+D*(X[I]+Span*.5),N,Top+(J+.5)*Step,Span,7,Step);
            }
        }
    }
}

static void Hothouse(FKit& K,int E)
{
    constexpr int N=-4060,L=3660,R=370;
    // Exhaust fan and its safety grille sit entirely in the arch. The full
    // doorway, growing shelves and original strip light stay open beneath.
    constexpr int Front=N-L/2, FanZ=478;
    K.B("steel",E,Front-10,FanZ,214,19,214);
    K.Disc("zinc",E,Front-25,FanZ,101,14);
    K.Disc("dark",E,Front-34,FanZ,92,9);
    for(int J=0;J<6;++J)
    {
        const double Angle=J*PI/3;
        K.B("zinc",E+49*FMath::Cos(Angle),Front-42,FanZ+49*FMath::Sin(Angle),
            77,9,29,false,FRotator(0,0,-J*60+14));
    }
    K.Disc("brass",E,Front-51,FanZ,22,13);
    for(int I=-3;I<=3;++I)
        K.B("steel",E+24*I,Front-60,FanZ,4,6,2*FMath::Sqrt(101.*101-24.*24*I*I));
    K.B("rust",E,Front-63,FanZ,209,8,5);
    for(int D:{-1,1})
    {
        K.Beam("steel",P(E+D*103,Front-8,FanZ-103),P(E+D*270,Front-8,520),11);
        K.B("steel",E+D*103,Front-11,324,10,16,118);
        K.B("zinc",E+D*274,Front-9,169,9,14,199);
        K.B("steel",E+D*377,N,95,13,L,14);
        K.B("channel",E+D*382,N,76,12,L,10);
        for(int J=-5;J<=5;J+=2)
        {
            const int Y=N+305*J;
            K.B("rust",E+D*380,Y,88,21,24,54);
            K.B("brass",E+D*391,Y,87,6,10,11);
        }
        K.B("steel",E+D*185,N,586,9,L,10);
        K.B("steel",E+D*320,N,450,9,L,10);
    }
    // Two or three bands identify the seedling line from across the yard.
    K.B("dark",E+193,Front-7,245,142,12,45);
    for(int J=0;J<(E<-3000?2:3);++J)
        K.B("straw",E+158+J*34,Front-16,245,21,11,36,false,FRotator(0,0,-17));
    K.B("rust",E-255,Front-16,151,132,29,65);
    K.B("channel",E-255,Front-34,156,108,12,33);
    K.B("brass",E-216,Front-44,155,12,8,19);
    K.Beam("steel",P(E-255,Front-21,126),P(E-255,Front-21,81),9);
    K.Beam("steel",P(E-255,Front-21,81),P(E-372,Front-4,81),9);
    K.B("concrete",E,N,5,745,L,12,true);
    for (int D:{-1,1})
    {
        K.B("concrete",E+D*R,N,53,21,L,110,true);
        K.Sash(P(E+D*R,N,186.5),P(0,L,0),P(0,0,157),24,1,true,"zinc",5,11);
        K.B("dark",E+D*R,N,265,13,L,13);
        K.B("dark",E+D*199,N,67,136,L-170,126,true);
        for (int H:{134,223})
        {
            K.B("wood",E+199*D,N,H,144,L-165,15);
            UStaticMesh* Seedling=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/PolygonFarm/Meshes/Plants/SM_Prop_Cabbage_01_M.SM_Prop_Cabbage_01_M"));
            if (Seedling)
            {
                auto* Tray=K.Batch(TEXT("Nursery"),false,false,Seedling);
                for (int J=-32;J<=32;++J) for (int Q:{-1,1})
                    Tray->AddInstance(FTransform(FRotator(0,J*53,0),P(E+199*D+Q*33,N+J*52,H+10-Seedling->GetBoundingBox().Min.Z*1.65),FVector(1.65)));
            }
        }
        for (int End:{-1,1})
        {
            K.Sash(P(E+D*248,N+End*L/2,167.5),P(244,0,0),P(0,0,195),2,2,true);
            K.B("dark",E+D*126,N+End*L/2,133,13,17,270,true);
            K.B("zinc",E+D*249,N+End*L/2,35,241,21,70,true);
            for(int J=-2;J<=2;++J)
                K.B("steel",E+D*(249+J*46),N+End*(L/2+11),35,7,7,68);
        }
    }
    ArchLights(K,E,Front,true);
    ArchLights(K,E,N+L/2,false);
    for (int I=0;I<12;++I)
    {
        const double A=I*PI/12.,B=(I+1)*PI/12.;
        const FVector Start=P(E+R*FMath::Cos(A),N,265+R*FMath::Sin(A));
        const FVector End=P(E+R*FMath::Cos(B),N,265+R*FMath::Sin(B));
        K.Sash((Start+End)/2,P(0,L,0),End-Start,12,1,true,"steel",7,9);
    }
    for (int J=-6;J<=6;++J)
    {
        int Y=N+J*305;
        for (int S:{-1,1}) K.B("steel",E+S*R,Y,134,12,10,268);
        for (int I=0;I<12;++I)
        {
            double A=I*PI/12.,B=A+PI/12.;
            K.Beam("steel",P(E+R*FMath::Cos(A),Y,265+R*FMath::Sin(A)),
                   P(E+R*FMath::Cos(B),Y,265+R*FMath::Sin(B)),14);
        }
        K.B("steel",E,Y,265,R*2,9,9);
        K.B("warm",E,Y,360,180,13,9);
        if (J%3==0) K.Light(E,Y,305,15300,834);
    }
    K.B("steel",E,N,636,17,L,13);
    K.Crate(E+231,N-L/2-78,0);
}

static void Windmill(UWorld* W,int E)
{
    FKit K(Assembly(W,P(E,-8680,0)));
    for(int H:{169,620,1161}) K.C("steel",0,0,H,25,14);
    K.B("dark",0,53,1216,91,57,55);
    K.B("zinc",0,32,1264,92,113,9);
    for(int I=-2;I<=2;++I) K.B("bone",0,83,1217+I*9,75,9,4);
    K.C("concrete",0,0,61,76,143,true);
    K.C("bone",0,0,637,21,1180,true);
    K.B("steel",0,0,1220,80,157,80);
    auto* Rotor=Assembly(W,P(E,-8770,1220));
    FKit R(Rotor);
    R.B("bone",0,0,0,58,58,58);
    for (int I=0;I<3;++I)
    {
        double A=I*2*PI/3;
        R.Beam("bone",P(0,0,0),P(178*FMath::Cos(A),0,178*FMath::Sin(A)),33,16);
        R.Beam("bone",P(178*FMath::Cos(A),0,178*FMath::Sin(A)),P(331*FMath::Cos(A),0,331*FMath::Sin(A)),19,10);
    }
    FTimerHandle Handle;
    W->GetTimerManager().SetTimer(Handle,FTimerDelegate::CreateWeakLambda(Rotor,[Rotor]()
    {
        Rotor->AddActorLocalRotation(FRotator(0,0,1.4));
    }),1.f/30,true);
}

// A single box defines both faces and the clean top edge. Keep the forklift
// apron clear on both sides. The lab ramp and the truck lane are farther east/west.
static void FreightDivider(FKit& K)
{
    constexpr int E=1280,N=-7080;
    K.B("concrete",E,N,54.5,350,36,111,true);
    for (int D:{-1,1})
    {
        const double Face=N+D*18.5;
        K.B("concrete_dark",E,Face,13,350,1,26);
        K.B("oxblood",E,Face,80,350,1,36);
        for (int X:{-153,-116,116,153}) K.B("bone",E+X,Face+D,80,13,1,34,false,FRotator(0,0,D*26));
        for (int X:{-132,132})
        {
            K.B("dark",E+X,Face+D,40,44,2,12);
            K.B("brass",E+X,Face+D*2,42,38,1,3);
        }
        K.B("rust",E+D*171,N,54,8,39,109);
        K.B("steel",E+D*171,N,109,8,39,2);
    }
}

// Pressed metal numerals are part of the assembly, so they also read at a
// distance without a text-render component or a separate font material.
static void BayNumber(FKit& K,int E,int N,int Z)
{
    K.B("dark",E,N,Z,357,18,202);
    K.B("oxblood",E,N-11,Z,341,8,186);
    for (int D:{-1,1})
    {
        K.B("bone",E-69+D*49,N-18,Z,19,6,137);
        K.B("bone",E-69,N-18,Z+D*63,96,6,17);
        for (int T:{-1,1}) K.B("zinc",E+D*153,N-17,Z+T*77,6,4,6);
    }
    K.B("bone",E+99,N-18,Z,19,6,143);
    K.B("bone",E+74,N-18,Z-21,113,6,18);
    K.Beam("bone",P(E+25,N-18,Z-21),P(E+83,N-18,Z+65),7,17);
}

static void LodgeExterior(FKit& K,FKit& Frame,int N,int Style)
{
    constexpr int E=3070;
    // The open fan above each gable was visible from the street. Step the
    // weatherboard lengths to meet the sheet roof and cap both rakes.
    for (int D:{-1,1})
    {
        const int X=E+D*451;
        Frame.B("dark",X,N,350,18,1028,26);
        K.B("zinc",X+D*11,N,353,13,1036,12);
        K.B("dark",E+D*427,N,82,10,896,12);
        for (int Y:{-428,-252,252,428})
        {
            K.B("rust",E+D*428,N+Y,205,12,17,287);
            K.Beam("steel",P(E+D*421,N+Y,296),P(X,N+Y,350),8);
        }
        // Downpipes are tight to the foundation, clear of the sill and porch.
        K.C("steel",X,N+385,184,8,340);
        for (int H:{73,286}) K.C("brass",X,N+385,H,11,8);
        K.Beam("steel",P(X,N+385,18),P(X+D*21,N+385,5),12);
        Frame.B(Style==2?"painted":"wood",E+D*446,N,262,74,485,9,false,FRotator(0,0,D*13));
        K.B("zinc",E+D*439,N,119,38,472,8);
        K.B("brass",E+D*484,N,253,5,490,7);
        for (int Y:{-220,220}) K.Beam("steel",P(E+D*419,N+Y,202),P(E+D*474,N+Y,253),5);
        // Framed shutters are folded against the wall, leaving the glass clear.
        for (int Y:{-321,321})
        {
            K.B(Style==0?"olive":"painted",E+D*438,N+Y,178,8,121,125);
            for (int J=0;J<5;++J) K.B("dark",E+D*443,N+Y,131+J*23,4,115,5);
            K.Beam("wood",P(E+D*448,N+Y-58,119),P(E+D*448,N+Y+58,238),7);
        }
        for (int J=0;J<6;++J) K.B("wood",E,N+D*477,386+23*J,764-119*J,13,24);
        for (int S:{-1,1})
        {
            K.Beam("dark",P(E,N+D*512,532),P(E+S*451,N+D*512,359),19,15);
            K.Beam("wood",P(E,N+D*489,393),P(E+S*203,N+D*489,446),13);
        }
        K.B("steel",E,N+D*494,439,59,25,105);
        for (int H:{413,438,463}) K.B("zinc",E,N+D*510,H,53,8,5);
        // Bring the porch eave down onto the existing posts.
        K.Beam("wood",P(E+D*223,N-657,222),P(E+D*223,N-542,311),11);
        K.C("rust",E+D*223,N-660,26,13,45);
        K.C("brass",E+D*223,N-660,116,8,9);
    }
    K.B("zinc",E,N,539,41,1052,14);
    K.B("steel",E,N-675,279,493,13,18);
    K.B("warm",E,N-666,269,87,9,5);
    // Flashed flue, weather hood, and a short run of individual standing seams.
    K.B("dark",E+233,N+233,456,105,110,16,false,FRotator(0,0,21));
    K.C("rust",E+233,N+233,621,35,19);
    for (int D:{-1,1}) K.C("steel",E+233+D*22,N+233,648,3,44);
    K.C("steel",E+233,N+233,673,47,10);
    for (int I=-5;I<=5;++I)
        K.Beam("steel",P(E+17,N+I*89,536),P(E+432,N+I*89,377),4);
    // Vary the three buildings at the shared entrance without touching the doors.
    if (Style==2)
    {
        K.B("oxblood",E+306,N-495,312,110,15,89);
        for (int I:{0,1}) K.B("bone",E+306,N-505,312,I?58:14,7,I?14:58);
    }
    else
    {
        K.B(Style?"olive":"painted",E-304,N-493,305,147,13,58);
        for (int I=0;I<=Style;++I) K.B("bone",E-324+I*33,N-502,305,16,6,40);
    }
}

static void Ramparts(UWorld* W,FKit& K)
{
    // One shared render batch per module, with simple solid hulls independent of the trim.
    auto Make=[&](const TCHAR* Name)
    {
        auto* Owner=Assembly(W);
        auto* Batch=NewObject<UInstancedStaticMeshComponent>(Owner);
        Batch->SetupAttachment(Owner->GetRootComponent());
        Batch->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/0_/Farmstead/SM_%s.SM_%s"),Name,Name)));
        Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Batch->SetCanEverAffectNavigation(false);
        Batch->SetVisibleInRayTracing(false);
        return Batch;
    };
    auto* Walls=Make(TEXT("Curtain"));
    auto* Towers=Make(TEXT("Watch"));
    auto* Gates=Make(TEXT("Crown"));
    auto Tower=[&](int E,int N,double Scale)
    {
        Towers->AddInstance(FTransform(FQuat::Identity,P(E,N,0),FVector(1,1,Scale)));
        K.B("slate",E,N,1150*Scale,455,455,2300*Scale,true);
    };
    for(int D:{-1,1})
    {
        for(int I=0;I<35;++I)
            Walls->AddInstance(FTransform(FRotator(0,90,0),P(D*3970,-8900+400*I,0)));
        K.B("slate",3970*D,-2100,819,92,14000,1640,true);
        for(int N:{-9110,-6650,-2080,1260,4930})
        {
            // The Kings Hwy ramp runs along E=4259. Keep the northeast
            // tower's plinth, buttresses and collision inside its west rail.
            const int TowerEast=(D==1 && N==4930)?3780:4180*D;
            Tower(TowerEast,N,N==-9110||N==4930?1.16:.92);
        }
        for(int N:{-9110,4930})
        {
            int Mid=N>0?650:0;
            double Start=Mid+D*455;
            double Step=(3970*D-Start)/9.;
            for(int I=0;I<9;++I)
                Walls->AddInstance(FTransform(FRotator::ZeroRotator,P(Start+Step*(I+.5),N,0),FVector(1,FMath::Abs(Step)/400.,1)));
            K.B("slate",Start+4.5*Step,N,820,9*FMath::Abs(Step),92,1640,true);
            Tower(Mid+D*(N>0?687:1550),N,N>0?.89:1.12);
            if(N<0) Tower(D*682,N,.84);
            if(D==1)
            {
                Gates->AddInstance(FTransform(FRotator(0,N>0?180:0,0),P(Mid,N,0)));
                K.B("onyx",Mid,N,1870,912,98,168,true);
            }
            K.Light(Mid+D*420,N-285,310,18200,685);
            K.Light(Mid+D*420,N+285,310,14200,620);
        }
    }
    Walls->RegisterComponent();
    Towers->RegisterComponent();
    Gates->RegisterComponent();
}

static void CausewayFinish(FKit& K)
{
    // One sub-base ties the concrete pavers into the soil instead of leaving
    // bright sky or dark open slots between them. The original ground owns collision.
    K.B("concrete_dark",0,-4560,-4,672,9120,11);
    for (int I=0;I<30;++I)
    {
        const int N=-8910+300*I;
        K.B("slate",0,N,3.8,11,300,1.3);
        K.B("slate",0,N+150,3.6,566,4,1.3);
        for (int D:{-1,1})
        {
            K.B("gravel",D*365,N,-3,54,298,7.3);
            K.B("steel",D*306,N,3,7,299,3);
            K.B("rust",D*325,N+148,3,33,12,5);
            // Chipped edge paint on the slips where the field crossings meet the lane.
            if (I%7==1 || I%7==5)
                for (int J=0;J<3;++J)
                    K.B("chalk",D*248,N-44+J*44,5.6,17,25,.8,false,FRotator(0,D*17,0));
        }
    }
    K.B("tread",0,-9129,1,580,139,5);
    K.B("concrete_dark",0,-30,1,608,66,5);
    for (int D:{-1,1})
    {
        K.B("steel",D*289,-9129,4,8,134,3);
        for (int N:{-8420,-6550,-4450,-2250,-180})
        {
            int E=D*355;
            K.B("concrete_dark",E,N,13,59,61,29);
            K.C("steel",E,N,32,25,11);
            K.C("brass",E,N,100,16,13);
            K.C("warm",E,N,111,12,9);
            K.C("steel",E,N,119,16,9);
            K.B("steel",E,N,254,21,24,80);
            K.B("painted",E,N-15,255,37,8,63);
            K.B("bone",E,N-21,265,24,4,8);
            K.B("steel",D*266,N,389,82,46,6);
        }
    }
    // Distribution cables connect each gate winch to the wall conduit.
    for (int N:{-9110,4930})
    {
        const int E=N>0?650:0;
        for (int D:{-1,1})
        {
            K.B("steel",E+D*1248,N,494,19,21,76);
            FVector Last=P(E+D*480,N,574);
            for (int I=1;I<=8;++I)
            {
                double T=I/8.;
                FVector Next=P(E+D*(480+768*T),N,574-50*T-163*T*(1-T));
                K.Beam("rubber",Last,Next,5);
                Last=Next;
            }
        }
    }
}

// Greyline 05. The entrance looks west, the clinic is north of the cylinder.
static void Specimen(UWorld* W,int N)
{
    Detail(W,TEXT("Containment"),3070,N,6);
    Detail(W,TEXT("Gallery"),3070,N,6);
    auto* Fluid=Detail(W,TEXT("StasisGlass"),3070,N,6);
    auto* Body=Detail(W,TEXT("Vesper"),3085,N-55,621);
    auto* Tail=Detail(W,TEXT("VesperTail"),3085,N-55,621);
    if(!Fluid || !Body || !Tail) return;
    Fluid->SetCastShadow(false);
    Fluid->SetTranslucentSortPriority(-1);
    auto* Host=Body->GetOwner();
    Host->Tags.Add("GreylineVesper");
    auto* Bubbles=NewObject<UInstancedStaticMeshComponent>(Host);
    Bubbles->SetupAttachment(Host->GetRootComponent());
    Bubbles->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    Bubbles->SetMaterial(0,Finish(TEXT("aqua")));
    Bubbles->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Bubbles->SetCanEverAffectNavigation(false);
    Bubbles->SetCastShadow(false);
    Bubbles->SetVisibleInRayTracing(false);
    constexpr int Count=144;
    TArray<FTransform> Transforms;
    Transforms.Init(FTransform(FQuat::Identity,FVector::ZeroVector,FVector(.001)),Count);
    Bubbles->AddInstances(Transforms,false,false,false);
    Bubbles->RegisterComponent();
    auto* Glow=NewObject<UPointLightComponent>(Host);
    Glow->SetupAttachment(Host->GetRootComponent());
    Glow->SetRelativeLocation(P(-198,95,331));
    Glow->SetLightColor(FLinearColor(.12f,1,.8f));
    Glow->SetAttenuationRadius(612);
    Glow->SetCastShadows(false);
    Glow->RegisterComponent();
    FTimerHandle Pulse;
    const TWeakObjectPtr<UStaticMeshComponent> Fin=Tail;
    // Absolute game time is identical for all timer catch-up calls in one frame.
    FTimerManagerTimerParameters Timing;
    Timing.bLoop=true;
    Timing.bMaxOncePerFrame=true;
    W->GetTimerManager().SetTimer(Pulse,FTimerDelegate::CreateWeakLambda(Host,
        [Body,Fin,Bubbles,Glow,Transforms=MoveTemp(Transforms)]() mutable
    {
        if(!IsValid(Body) || !Fin.IsValid()) return;
        const double T=Body->GetWorld()->GetTimeSeconds();
        const double Sway=FMath::Sin(T*.81);
        const double Breath=FMath::Sin(2.1*T);
        const FVector Offset=P(4*FMath::Cos(T*.63),6*Sway,14*FMath::Sin(T*1.13));
        Body->SetRelativeLocationAndRotation(Offset,FRotator(1.4*Sway,4*Sway,0));
        Body->SetRelativeScale3D(FVector(1+.013*Breath,1+.017*Breath,1));
        Fin->SetRelativeLocationAndRotation(Offset,FRotator(2*Sway,4*Sway+9*FMath::Sin(T*1.52-.9),2*Sway));
        Glow->SetIntensity(6100+1750*Breath);
        for(int I=0;I<Count;++I)
        {
            const double H=FMath::Fmod(I*137.+T*(39+I%23*3),1190.);
            const double A=I*2.39996+.054*FMath::Sin(T+I);
            const double R=145.+I%7*9;
            const FVector Pos=P(R*FMath::Sin(A)-15,R*FMath::Cos(A)+55,H-439);
            const double Size=(.025+.009*(I%6))*FMath::Min(1.,FMath::Min(H,1190.-H)/48.);
            Transforms[I]=FTransform(FQuat::Identity,Pos,FVector(Size));
        }
        Bubbles->BatchUpdateInstancesTransforms(0,Transforms,false,true,true);
    }),1.f/30,Timing);
}

static void ResearchDeck(UWorld* W,int N,int I)
{
    FRoom A(W,3070,N,6+500*I);
    // The upper gallery in containment.py rotates the workbenches a quarter turn.
    auto InstrumentDesk=[&](int X,int Y,int Width)
    {
        for(int D:{-1,1}) for(int J=0;J<3;++J)
        {
            const double U=X+D*Width*.35;
            const FVector Face=I==2 ? FVector(49-Y,-U,32+J*16) : FVector(-U,Y-49,32+J*16);
            A.Storage(Face,I==2?180:90,FVector2D(Width*.19,14),false,ECitySupply::Crackers,
                D==1 && J==2 && X< -300 ? 1 : 0);
        }
    };
    // Invisible furniture bounds leave the rounded mesh edges exposed.
    auto Block=[&](int X,int Y,int H,int Width,int Depth,int Height,bool VisibilityOnly=false)
    {
        auto* Shape=NewObject<UBoxComponent>(A.Owner);
        Shape->SetupAttachment(A.Owner->GetRootComponent());
        Shape->SetRelativeLocation(P(Y,-X,H));
        Shape->InitBoxExtent(FVector(Width,Depth,Height)*.5);
        if(VisibilityOnly)
        {
            Shape->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Shape->SetCollisionResponseToAllChannels(ECR_Ignore);
            Shape->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
            Shape->SetGenerateOverlapEvents(false);
            Shape->SetCanEverAffectNavigation(false);
        }
        else Shape->SetCollisionProfileName(TEXT("BlockAll"));
        Shape->RegisterComponent();
        return Shape;
    };
    A.B("alloy",640,0,237,22,1260,475,true);
    if(I) A.B("glass",-650,0,232,9,1260,465,true);
    else
    {
        for(int D:{-1,1}) Block(390*D,-648,144,480,30,288);
        A.Light(-878,0,286,11500,498,FLinearColor(1,.56f,.22f));
        A.Light(-406,347,221,7500,359,FLinearColor(1,.78f,.44f));
        A.B("glass",-650,0,407,9,960,140,true);
        Block(0,-671,320,460,74,76);
        Block(-403,-332,50,260,80,100);
        InstrumentDesk(-403,-332,260);
        Block(-376,545,151,356,102,302);
        for(int D:{-1,1}) Block(360+D*105,-313,132,27,51,264);
        Block(311,-788,73,45,35,146);
    }
    A.B("glass",0,-630,235,1300,10,470,true);
    if(I==1)
    {
        // N+630 .. N+990: fully walkable, no teleport or hidden wall in either threshold.
        A.B("glass",245,630,235,810,10,470,true);
        A.B("glass",-545,630,235,210,10,470,true);
        A.Light(-300,805,245,4300,315,FLinearColor(.41f,.85f,1));
        A.B("glass",-300,630,402,280,10,136,true);
        A.B("alloy",-300,810,-11,281,376,22,true);
        A.B("slate",-300,810,321,293,376,17,true);
        for(int D:{-1,1}) A.B("glass",-300+D*136,810,154,8,362,308,true);
        Block(-205,437,51,675,83,102);
        for(int X:{-434,-205,24}) InstrumentDesk(X,437,219);
    }
    else A.B("glass",0,630,235,1300,10,470,true);
    if(I==2)
    {
        A.B("onyx",0,0,468,1300,1260,23,true);
        for(int J=-1;J<=1;++J)
        {
            const int Y=-371+39*FMath::Abs(J);
            // Keep the original walking bounds. A ray must be able to pass
            // beside the chair and reach either drawer bank under the desk.
            Block(Y-43,-J*194,55,185,175,110)->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
            Block(Y,-J*194,50,82,176,100,true);
            Block(Y-103,-J*194,29,66,66,58,true);
            Block(Y-133,-J*194,92,15,63,91,true);
            InstrumentDesk(J*194,Y,176);
        }
    }
    Block(360,507,151,309,36,302);
    // Tank and guardrail bound the inaccessible centre. Narrow collision-only
    // strips follow the atrium opening without a solid slab across the light well.
    if(!I) A.C("onyx",0,0,65,218,128,true);
    for(int J=0;J<24;++J)
    {
        const double Angle=J*PI/12;
        auto* Guard=NewObject<UBoxComponent>(A.Owner);
        Guard->SetupAttachment(A.Owner->GetRootComponent());
        Guard->SetRelativeLocationAndRotation(P(222*FMath::Sin(Angle),222*FMath::Cos(Angle),250),FRotator(0,15*J,0));
        Guard->InitBoxExtent(FVector(6,31,251));
        Guard->SetCollisionProfileName(TEXT("BlockAll"));
        Guard->RegisterComponent();
    }
    for(int D:{-1,1})
    {
        Block(435*D,0,-18,390,1300,36);
        if(!I || D>0) Block(0,445*D,-18,480,410,36);
        for(int S:{-1,1}) if(!I || S>0) Block(188*D,188*S,-18,106,106,36);
        if(I) Block(244*D,-324,53,10,648,108);
    }
    A.Light(-335,-174,362,20500,748,FLinearColor(1,.76f,.51f));
    A.Light(278,271,343,20600,671,FLinearColor(.72f,.9f,1));
    A.Light(-88,48,169,5800,498,FLinearColor(.14f,.98f,.77f));
}

static void EastBuildings(UWorld* W)
{
    Detail(W,TEXT("Joy"),3070,-4390,6,3600);
    for(const auto& Building:East)
    {
        const int N=Building.North;
        if(Building.Research()) Specimen(W,N);
        for(int I=0;I<Building.Floors;++I)
        {
            Lift(W,Building.Pad(I),true,true,Building.Research());
            if(Building.Research()) { ResearchDeck(W,N,I); continue; }
            if(N==-2460 && !I) continue;
            FRoom A(W,3070,N,Building.Base(I));
            A.B("slate",0,0,-12,1160,1260,24,true);
            A.B("alloy",0,630,245,1160,24,490,true);
            A.B("slate",0,0,488,1160,1260,20,true);
            // east.py supplies the visible cladding and mullions. Only put
            // glass inside its reveals, leaving the sill and lintel solid.
            if(N==-4540 && I==1)
            {
                // Preserve the bridge opening between -440 and -160.
                A.B("alloy",-510,-630,58,140,20,116,true);
                A.B("alloy",210,-630,58,740,20,116,true);
                A.B("alloy",0,-630,417.5,1160,20,145,true);
                A.B("onyx",-452.5,-630,230.5,25,20,229,true);
                A.B("onyx",-157.5,-630,230.5,5,20,229,true);
                A.Sash(P(155,-630,230.5),P(620,0,0),P(0,0,229),4,1,true,"nickel",14,24);
            }
            else if(I)
            {
                A.B("alloy",0,-630,58,1160,20,116,true);
                A.B("alloy",0,-630,417.5,1160,20,145,true);
                A.Sash(P(0,-630,230.5),P(930,0,0),P(0,0,229),6,1,true,"nickel",14,24);
            }
            else A.Portal(0,-630,580,480,"alloy",150,FIntRect(155,116,465,345));
            for(int D:{-1,1})
            {
                if(I) A.B("onyx",D*522.5,-630,230.5,115,20,229,true);
                else A.Sash(P(D*310,-630,230.5),P(310,0,0),P(0,0,229),2,1,true,"nickel",14,24);
                A.B("alloy",D*580,0,58,20,1260,116,true);
                A.B("alloy",D*580,0,417.5,20,1260,145,true);
                for(int Side:{-1,1}) A.B("onyx",D*580,Side*574.5,230.5,20,111,229,true);
                A.Sash(P(D*580,0,230.5),P(0,1038,0),P(0,0,229),6,1,true,"onyx",16,26);
                if(N==-450)
                    A.B("onyx",D*449,-106,138,122,496,276,true);
                else if(N==-4540)
                {
                    A.B("alloy",D*290,495,39,142,60,78,true);
                    A.B("alloy",D*(I?331:358),I?40:120,31,I?112:143,I?206:59,62,true);
                    A.TerminalDrawers(D*290,495,true);
                    if(!I) A.TerminalDrawers(D*358,120,true);
                }
                else
                {
                    A.B("alloy",D*372,320,30,112,205,60,true);
                    A.B("alloy",D*340,-56,40,143,59,80,true);
                    if(I==1) A.TerminalDrawers(D*340,-56);
                }
            }
            if(N==-450)
            {
                A.B("onyx",0,430,40,854,57,80,true);
                if(I!=2 && I!=4) for(int J=-2;J<=2;++J) A.TerminalDrawers(J*176,430);
                if(I%2) A.C("onyx",0,110,45,74,90,true);
                else
                {
                    A.B("onyx",0,100,39,145,60,78,true);
                    A.TerminalDrawers(0,100);
                }
            }
            if(N==-4540 && !I) A.B("nickel",0,86,50,310,65,100,true);
            if(N==-4540 && I)
            {
                A.B("alloy",0,492,40,142,60,80,true);
                A.TerminalDrawers(0,492,true);
            }
            A.Light(0,40,380,34000,830,N==-4540?FLinearColor(.78f,.9f,1):FLinearColor(1,.76f,.52f));
        }
    }
}

static void Campus(UWorld* W)
{
    FKit K(Assembly(W));
    K.bCampusWide=true;
    for (int D:{-1,1})
    {
        Windmill(W,D*3530);
        for (int N=-8530;N<-150;N+=310)
            K.B("tread",D*325,N,2,27,289,2);
    }
    // Only the larger overhangs and braces cast shadows. Small dressing shares
    // the campus batches and does not participate in ray tracing or navigation.
    FKit Frame(Assembly(W),true);
    Ramparts(W,K);
    CausewayFinish(K);
    LodgeExterior(K,Frame,-2460,0);
    FreightDivider(K);
    Hothouse(K,-3420);
    Hothouse(K,-2560);
    EastBuildings(W);
    Lodge(W,-2460,0);
    Salvage(W);
    for (int S:{-1,1})
    {
        K.B("steel",-3030+S*396,-912,626,871,1970,33,false,FRotator(0,0,S*15));
        K.Solar(-3030+S*396,-912,662,693,1760,S*15);
    }
    K.B("painted",-3030,-912,556,1190,1862,115);
    K.B("painted",-3030,-912,654,525,1861,100);
    K.Light(-2770,-1920,296,3300,467);
    for (int N:{-7230,-7790})
    {
        K.C("zinc",-3230,N,257,239,522,true);
        for (int H:{45,366,512}) K.C("steel",-3230,N,H,248,13);
        K.C("dark",-3230,N,540,48,55);
        // Sight tubes and graduated floats face the paddock.
        K.B("dark",-2988,N,218,24,57,280);
        K.B("channel",-2971,N,218,14,34,265);
        K.B("brass",-2962,N,N==-7230?271:169,9,35,17);
        for(int J=0;J<8;++J) K.B("bone",-2963,N+17,106+J*32,7,16,5);
        for(int Z:{77,359}) K.B("steel",-2980,N,Z,51,63,17);
        K.B("rust",-3230,N,577,32,32,62);
    }
    K.B("rust",-3230,-7510,601,32,590,31);
    for(int Y:{-7350,-7670}) K.B("steel",-3230,Y,601,49,23,49);
    // Paddock, solid rails and faceted cattle.
    for (int D:{-1,1})
    {
        K.B("wood",-1570+D*694,-7650,58,12,1350,118,true);
        K.B("wood",-1570,-7650+D*670,58,1390,12,118,true);
        for (int J=-3;J<=3;++J)
        {
            K.B("rust",-1570+D*694,-7650+J*221,76,18,18,152);
            K.B("rust",-1570+J*230,-7650+D*670,76,18,18,152);
        }
    }
    for (int I=0;I<3;++I)
    {
        auto* Cow=Assembly(W,P(-1910+I*335,-7570+(I%2? -381:176),0));
        Cow->SetActorRotation(FRotator(0,37+I*98,0));
        FKit A(Cow);
        A.B("bone",0,0,111,82,174,85,true);
        A.B(I==1?"dark":"rust",0,28,114,85,76,84);
        for (int S:{-1,1}) for (int T:{-1,1})
        {
            A.B("bone",S*27,T*65,38,21,20,73);
            A.B("dark",S*27,T*65,8,23,23,17);
        }
        A.B("rust",0,101,121,61,68,62,false,FRotator(-19,0,0));
        A.B("canvas",0,132,104,53,25,31);
        for (int D:{-1,1})
        {
            A.B("dark",D*30,114,131,6,7,7);
            A.B("rust",D*38,93,143,25,14,12);
        }
        A.Beam("dark",P(0,-86,141),P(4,-105,49),7);
    }
    // Flush segmented concrete spine and hooded work lights.
    for (int I=0;I<30;++I)
    {
        int Y=-8910+I*300;
        K.B("concrete_dark",0,Y,0,611,299,6);
        for (int D:{-1,1})
        {
            K.B("concrete",D*144,Y,3,278,297,4);
            K.B("brass",D*269,Y,6,6,212,1);
        }
    }
    for (int N:{-8420,-6550,-4450,-2250,-180}) for (int D:{-1,1})
    {
        const int E=355*D;
        K.C("steel",E,N,194,7,388);
        K.C("rust",E,N,47,16,94);
        K.B("steel",D*311,N,381,104,10,12);
        K.Beam("steel",P(E,N,303),P(D*282,N,377),7);
        K.B("dark",D*265,N,373,56,35,12);
        K.B("warm",D*265,N,364,48,27,7);
        K.Light(D*249,N,331,25500,821);
    }
    // Gate hardware, supply racks and an open sided collection point.
    for (int D:{-1,1})
    {
        K.B("tread",0,-9210+D*19,2,1610,10,6);
        K.B("steel",D*394,-9200,190,16,26,380);
        for (int H:{45,390}) K.B("steel",D*594,-9290,H,469,17,16);
        K.B("steel",D*448,-9270,166,12,21,102);
        K.B("rust",D*417,-9270,166,78,15,7);
        for (int I=0;I<5;++I)
        {
            K.B("steel",D*3920,-8260+I*2570,556,14,14,331);
            K.B("steel",D*3830,-8260+I*2570,712,187,13,13);
            K.B("warm",D*3750,-8260+I*2570,695,77,44,10);
            K.Light(D*3700,-8260+I*2570,622,12500,1027);
        }
    }
    for (int N:{-6990,-7140,-7320}) K.Crate(-2760,N,0);
    for (int I=0;I<4;++I) K.Crate(1380+I*124,-7710,0);
    K.Solar(2840,-7660,410,518,698,0);
    for (int Y:{-7940,-7390}) for (int X:{2630,3060}) K.B("dark",X,Y,367,12,12,89);
    // West-side runnel, nursery lamps and harvest crates.
    for (int N:{-1150,-3350,-5550})
    {
        K.B("channel",-1944,N,5,76,1660,8);
        K.B("glass",-1944,N,13,74,1660,4);
        K.B("concrete",-1988,N,9,13,1670,22);
        for (int Y:{-681,0,681}) K.B("tread",-1944,N+Y,17,126,91,6);
    }
    for (int E:{-2560,-3420})
    {
        K.B("steel",E,-5911,287,295,37,16);
        K.B("warm",E,-5930,275,166,17,8);
        K.Light(E,-6011,240,4600,532);
        K.C("rust",E-166,-5912,75,7,146);
        K.C("brass",E-166,-5912,147,19,6);
    }
    K.B("canvas",0,4630,310,588,369,17,false,FRotator(9,0,0));
    for (int X:{-270,270}) K.C("steel",X,4760,162,8,334,true);
    for (int X:{-175,-60,55}) K.Crate(X,4670,0);
}

static void SiloFittings(FKit& K,int E)
{
    // Ladder and half hoops follow the southwest tangent of the shell.
    // Start above the base ring, out of the service door and freight court.
    auto At=[E](double Side,double Out,double Z)
    {
        return P(E+.8*Side-.6*Out,3660-.6*Side-.8*Out,Z);
    };
    for(int D:{-1,1})
    {
        K.Beam("steel",At(30*D,414,288),At(30*D,414,2170),7);
        for(int Z=318;Z<=2000;Z+=239)
            K.Beam("rust",At(30*D,377,Z),At(30*D,418,Z),9);
    }
    for(int Z=297;Z<2070;Z+=38)
        K.Beam("zinc",At(-30,414,Z),At(30,414,Z),5);
    for(int Z=582;Z<=2070;Z+=181)
    {
        for(int I=0;I<4;++I)
        {
            const double A=I*PI/4,B=(I+1)*PI/4;
            K.Beam("rust",At(46*FMath::Cos(A),414+58*FMath::Sin(A),Z),
                   At(46*FMath::Cos(B),414+58*FMath::Sin(B),Z),6);
        }
        K.Beam("rust",At(-46,414,Z),At(46,414,Z),6);
    }
    K.Beam("steel",At(0,472,582),At(0,472,2030),5);
    K.C("zinc",E,3660,2034,389,71);
    // Roof handrail with a break where the ladder rises over the lip.
    auto Rim=[E](int I,int H)
    {
        const double A=I*PI/12.;
        return P(E+377*FMath::Cos(A),3660+377*FMath::Sin(A),H);
    };
    for(int I=0;I<24;++I)
    {
        K.Beam("steel",Rim(I,2069),Rim(I,2174),7);
        if(I!=15) K.Beam("steel",Rim(I,2174),Rim(I+1,2174),8);
    }
    for(int Z:{442,934,1427,1886})
    {
        K.C("steel",E+180,3304,Z,25,21);
        K.B("rust",E+180,3330,Z,28,67,13);
    }
    for(int Z:{357,1626}) K.B("dark",E,3268,Z,166,23,111);
    // Single and double bars are repeated on the corresponding service hatches.
    for(int Z:{357,1626})
    {
        const int Count=E<-3000?1:2;
        for(int I=0;I<Count;++I)
            K.B("bone",E+49*I-24*(Count-1),3250,Z,21,16,91,false,FRotator(0,0,-13));
    }
    K.B("steel",E,3246,426,246,114,13);
    for(int D:{-1,1})
        K.Beam("rust",P(E+D*105,3289,365),P(E+D*105,3204,424),11);
}

static void Mill(UWorld* W)
{
    // Preserve the freight court and the side exit to Brooklyn behind the mill.
    FKit K(Assembly(W));
    for (int E:{-3210,-2370})
    {
        K.C("concrete_dark",E,3660,65,409,148,true);
        K.C("bone",E,3660,1055,390,1890,true);
        K.C("oxblood",E,3660,1625,393,169);
        for (int Z:{183,736,1230,1980,2070}) K.C("steel",E,3660,Z,397,10);
        for (int I=0;I<24;++I)
        {
            double U=E+392*FMath::Cos(I*PI/12),V=3660+392*FMath::Sin(I*PI/12);
            K.C("zinc",U,V,1024,3,2050);
        }
        for (int S:{-1,1})
        {
            K.C("steel",E+S*132,3660,2100,62,211);
            K.C("zinc",E+S*132,3660,2200,78,20);
        }
        K.C("rust",E+180,3304,1050,18,2070);
        K.Door(E,3266,0);
        SiloFittings(K,E);
    }
    // Terraced loading hall and stair tower.
    // A sorting trolley parked beside the existing M04 receiving lane.
    FRoom Cart(W,-1460,695,0);
    for(int D:{-1,1}) for(int J:{-1,1})
        Cart.C("dark",D*40,J*57,11,10,22);
    Cart.B("brass",0,0,24,111,159,9,true);
    for(int D:{-1,1}) Cart.B("steel",D*43,-73,61,5,6,76);
    Cart.B("dark",0,-73,97,94,8,9);
    Cart.B("wood",0,24,53,96,88,51,true);
    for(int S:{-1,1}) Cart.B("steel",S*31,24,54,8,90,53);
    Cart.B("slate",-6,19,96,62,31,34);
    for(int J=0;J<6;++J) Cart.B("dark",-19,3,85+4*J,26,3,2);
    Cart.B("warm",7,3,101,17,3,6);
    Cart.Beam("zinc",P(15,17,112),P(34,17,157),2);
    for(int J=-1;J<=1;++J)
    {
        Cart.C("oxblood",J*29,-46,54,12,52);
        Cart.C("brass",J*29,-46,82,5,6);
    }
    Museum(W);
    K.C("onyx",0,3680,768,490,328,true);
    for(int Z:{627,742,921}) K.C("gilt",0,3680,Z,512,21);
    for(int I=0;I<24;++I)
        K.C("nickel",491*FMath::Cos(I*PI/12),3680+491*FMath::Sin(I*PI/12),772,15,295);
    Command(W);
    Utilities(W);
    Lift(W,Lower,true);
    Lift(W,Upper,false);
}

// Dressing only. The continuous FarmGround underneath owns all traces and navigation.
static void Groundwork(UWorld* World)
{
    FKit K(Assembly(World));
    K.bCampusWide=true;
    FRandomStream R(71235);
    auto Rand=[&](float A,float B){ return R.FRandRange(A,B); };
    auto Patch=[&](const char* M,double E,double N,double Z,double W,double L,double H,double Yaw)
    {
        K.B(M,E,N,Z,W,L,H,false,FRotator(0,Yaw,0));
    };
    auto Verge=[&](double E,double N,double Z)
    {
        for (int J=0;J<6;++J)
        {
            const double Size=Rand(3,13);
            Patch(J%2?"slate":"silt",E+Rand(-36,36),N+Rand(-31,31),Z,Size,Size*1.46,Size*.56,Rand(0,180));
        }
        for (int J=0;J<9;++J)
        {
            const FVector Foot=P(E+Rand(-9,9),N+Rand(-9,9),Z-1);
            K.Beam(J%3?"straw":"olive",Foot,Foot+P(Rand(-17,17),Rand(-17,17),Rand(9,35)),Rand(1,3),1.2);
        }
    };
    // Short UV spans on the yard floor avoid stretching the dirt across the block.
    // Preserve a single walkable collision surface and keep the finish below the road.
    for (int X=0;X<8;++X) for (int Y=0;Y<14;++Y)
        Patch("alluvium",-3692.5+1055*X,-8890+1060*Y,-1.5,1055,1060,2.4,180*R.RandRange(0,1));
    for (int N:{-450,-2460,-4540})
    {
        for (int I=0;I<10;++I)
        {
            Verge(2540+I*122,N-(N==-4540?924:1040)+Rand(-36,36),.6);
            Verge(2550+I*126,N+(N==-2460?542:730)+Rand(-29,29),.6);
        }
        // Weathered timber edging and short sleeper returns at the thresholds.
        for (int D:{-1,1})
        {
            K.B("wood",3140,N-723+D*262,3,904,13,9);
            for (int J=0;J<5;++J)
                K.B("rust",2730+J*201,N-723+D*268,6,14,17,16);
        }
    }
    for (int I=0;I<16;++I)
    {
        const double E=Rand(2640,3610), N=Rand(-6690,-5740);
        Verge(3820+(E-3070)*.09,N,1);
    }
    for (int I=0;I<14;++I)
    {
        K.B("silt",1980,-245-I*467,1,20,460,6);
        for (int J=0;J<3;++J) Verge(2003,-65-I*467-J*157,1);
    }
    for (int D:{-1,1}) for (int J=0;J<7;++J)
        K.B("gravel",D*(453+J*224),-145,0,223,285,2);

    // A recessed drainage strip with steel bars across the mouth.
    auto Drain=[&](int E,int N,int L,double Z)
    {
        K.B("rubber",E,N,Z,29,L,1);
        for (int D:{-1,1}) K.B("steel",E+D*15,N,Z+1,3,L,2);
        for (int I=6;I<L;I+=10) K.B("tread",E,N-L/2+I,Z+1,28,4,2);
    };
    // Junction at the end of the concrete spine. Keep the top below the pawn's soles.
    K.B("slate",0,1350,-2,4360,2700,5);
    for (int I=-8;I<8;++I) for (int J=0;J<10;++J)
    {
        int E=I*270+135,N=J*270+135;
        const int Shade=R.RandRange(0,12);
        Patch(Shade==0?"slate":Shade<4?"silt":"concrete",E,N,-1,268,268,6,R.RandRange(0,3)*90);
        if (Shade==4 || Shade==6)
        {
            FVector A=P(E-135,N+Rand(-70,70),2.35);
            for (int T=0;T<5;++T)
            {
                FVector B=A+P(Rand(14,42),Rand(-21,21),0);
                K.Beam("slate",A,B,1.6,.47);
                if (T==2) K.Beam("slate",B,B+P(21,32,0),1,.4);
                A=B;
            }
        }
    }
    for (int D:{-1,1})
    {
        Drain(D*532,1340,2610,2.7);
        for (int I=0;I<13;++I) K.B("silt",D*495,100+I*200,3,33,198,3);
        for (int I=0;I<5;++I)
            K.B("chalk",D*274,54+I*88,3,7,60,1);
    }
    // Paved forecourt leading to the sanctuary.
    for (int I=0;I<8;++I) for (int J=-2;J<=2;++J)
        Patch(J==0?"slate":"concrete",J*156,577+I*219,2,153,216,5,0);
    for(int D:{-1,1}) K.B("brass",D*337,1343,5,5,1720,1);
    // Freight lane and worn diagonal bay markings.
    for (int I=0;I<6;++I) for (int J=0;J<9;++J)
        Patch((I+J)%4?"concrete_dark":"slate",-2300-I*280,145+J*290,0,278,288,4,R.RandRange(0,1)*180);
    for (int I=0;I<3;++I)
    {
        int E=-1020-I*695;
        K.B("chalk",E,265,3,564,9,1);
        for (int D:{-1,1}) K.B("chalk",E+D*279,381,3,9,224,1);
        for (int J=0;J<10;++J) Patch("chalk",E-225+J*49,302,3,19,58,1,32);
    }
    for (int D:{-1,1}) for (int I=0;I<54;++I)
    {
        const double N=-180+I*20;
        Patch("slate",-2850+D*87+FMath::Max(0.,450-N)*.18,N,2.8,22,Rand(3,10),.8,D*13);
    }
    // Residential threshold and dry garden paths.
    for (int N:{-450,-2460,-4540})
    {
        K.B("concrete_dark",3070,N,-5,890,968,14);
        K.B("gravel",2980,N-723,0,1170,526,3);
        for (int J=0;J<3;++J)
        {
            K.B("wood",3070,N-511-49*J,3,332,47,9);
            for (int D:{-1,1}) K.C("steel",3070+D*143,N-511-49*J,8,3,1);
        }
        for (int J=0;J<6;++J)
            Patch(J%2?"silt":"concrete",3060-J*159,N-786+Rand(-14,14),1,137,112,7,Rand(-5,5));
        for (int D:{-1,1}) for (int J=0;J<6;++J)
            Verge(3070+D*(N==-2460?482:705),N-625+J*196,1);
    }
    for (int J=0;J<13;++J)
        K.B("gravel",2245,-260-J*505,0,492,505,2);
    for (int J=0;J<12;++J)
        Patch("wood",1200+J*65,882,3,62,237,5,0);
    for (int J=0;J<6;++J) Verge(1120+J*152,734,3);
    // Repeated foot traffic at the ends of every field.
    for (int N:{-1150,-3350,-5550}) for (int D:{-1,1})
    {
        for (int J=0;J<3;++J)
            K.B("gravel",D*(642+J*507),N-1090,0,506,430,3);
        for (int J=0;J<9;++J)
        {
            Verge(D*(620+J*146),N-892+Rand(-19,19),2);
            if (D==1) Verge(1938+Rand(-24,24),N-740+J*185,1);
            else Verge(-2120+Rand(-14,14),N-740+J*185,1);
        }
    }
    for (int D:{-1,1}) for (int J=0;J<57;++J)
        Verge(D*Rand(3800,3890),-8900+J*239,0);
    for (int E:{-2560,-3420})
        for (int J=0;J<4;++J) K.B("concrete_dark",E,-5960-J*119,0,315,116,6);
    for (int J=0;J<7;++J)
        K.B("gravel",-1580,-7070-J*195,0,1350,194,2);
    for (int J=0;J<17;++J) Verge(-2235+J*80,-8330,1);
    for (int J=0;J<12;++J) Verge(2230+J*102,-8170,1);
}

bool Install(UWorld* World)
{
    if (FParse::Param(FCommandLine::Get(),TEXT("ClassicFarm"))) return false;
    // Only replace terrain pieces embedded in the original Brooklyn block.
    // Retain the hand pump, trade station, living quarter, depot and all six actors.
    AStaticMeshActor* Ground=nullptr;
    for (TActorIterator<AStaticMeshActor> It(World);It;++It)
        if (It->ActorHasTag("FarmGround")) { Ground=*It; break; }
    if (!Ground) return false;
    const double AssemblyStart=FPlatformTime::Seconds();
    for (TActorIterator<AStaticMeshActor> It(World);It;++It)
    {
        UStaticMesh* Surface=It->GetStaticMeshComponent()->GetStaticMesh();
        if (!Surface) continue;
        const auto Name=Surface->GetFName();
        // The farm and Greyline_SouthSalt in the old basin share SM_Basin.
        // Only retire scenery anchored in this block, never the distant floor.
        if ((Name=="SM_NY_Farm" || Name=="SM_Basin" || Name=="SM_Windbreak") &&
            FVector::DistSquared2D(It->GetActorLocation(),Ground->GetActorLocation())<FMath::Square(10000.))
        {
            It->SetActorHiddenInGame(true);
            It->SetActorEnableCollision(false);
        }
    }
    auto* Floor=Ground->GetStaticMeshComponent();
    Floor->SetCastShadow(false);
    Floor->SetMobility(EComponentMobility::Movable);
    Floor->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
    Floor->SetMaterial(0,Finish(TEXT("alluvium")));
    Floor->SetWorldTransform(FTransform(FQuat::Identity,P(0,-2000,-51),P(84.4,148.4,1)));
    Floor->SetCollisionProfileName(TEXT("BlockAll"));
    Floor->SetCanEverAffectNavigation(true);
    if (TActorIterator<ANavMeshBoundsVolume> It(World); It)
    {
        It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
        FVector O,H;
        It->GetActorBounds(false,O,H);
        It->SetActorScale3D(It->GetActorScale3D()*FVector(7300/FMath::Max(1.,H.X),4110/FMath::Max(1.,H.Y),1));
        It->SetActorLocation(P(0,-2000,0));
        if (auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World)) Nav->OnNavigationBoundsUpdated(*It);
    }
    Fields(World);
    Groundwork(World);
    Campus(World);
    CampusFittings(World);
    // Preserve pump identity, water and work orders. Only relocate the original yard pump.
    for (TActorIterator<AHandPump> It(World);It;++It)
    {
        const FVector At=It->GetActorLocation();
        if (FVector::DistSquared2D(At,P(-160,900,0))<FMath::Square(400.))
        {
            It->GetRootComponent()->SetMobility(EComponentMobility::Movable);
            It->SetActorLocation(P(2930,2500,At.Z));
            UE_LOG(LogAshFarm,Display,TEXT("Sanctuary pump %s"),*It->GetActorLocation().ToString());
        }
    }
    Detail(World,TEXT("Sanctuary"));
    Detail(World,TEXT("EmberWyrm"));
    Mill(World);
    UE_LOG(LogAshFarm, Log, TEXT("Farmstead assembly %.2f ms"), (FPlatformTime::Seconds()-AssemblyStart)*1000.);
    return true;
}
}
