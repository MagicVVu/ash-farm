#include "SeedLab.h"
#include "CitySupplies.h"
#include "Farmstead.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Math/RandomStream.h"
#include "Engine/DataTable.h"
#include "PlantTypes.h"

// Local X faces the beds. Use standard meshes for the existing non-instanced shaders.
namespace SeedWorkshop
{
    AActor* Group(UWorld* World,FVector P)
    {
        AActor* A=World->SpawnActor<AActor>();
        auto* Root=NewObject<USceneComponent>(A);
        A->SetRootComponent(Root);
        Root->RegisterComponent();
        A->SetActorLocation(P);
        A->Tags.Add("SeedWorkshop");
        return A;
    }

    struct FKit
    {
        AActor* Actor;
        explicit FKit(AActor* A):Actor(A) {}

        void Box(const TCHAR* Mat,double X,double Y,double Z,double L,double W,double H,
                 bool Solid=false,FRotator Rot=FRotator::ZeroRotator,UStaticMesh* Mesh=nullptr)
        {
            auto* Part=NewObject<UStaticMeshComponent>(Actor);
            Part->SetupAttachment(Actor->GetRootComponent());
            Part->SetStaticMesh(Mesh?Mesh:LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            if (!Mesh)
            {
                const FString Path=FString::Printf(TEXT("/Game/0_/Warehouse/Greyline/Materials/M_%s.M_%s"),Mat,Mat);
                Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*Path));
            }
            Part->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));
            Part->SetCanEverAffectNavigation(Solid);
            Part->SetCastShadow(FCString::Strcmp(Mat,TEXT("glass"))!=0);
            Part->SetRelativeTransform(FTransform(Rot,FVector(X,Y,Z),FVector(L,W,H)/100.));
            Part->RegisterComponent();
        }

        void Lamp(int X,int Y,int Z,float Power)
        {
            Box(TEXT("dark"),X,Y,Z,28,44,8);
            Box(TEXT("warm"),X,Y,Z-6,22,36,6);
            auto* Light=NewObject<UPointLightComponent>(Actor);
            Light->SetupAttachment(Actor->GetRootComponent());
            Light->SetRelativeLocation(FVector(X,Y,Z-22));
            Light->SetLightColor(FLinearColor(1,.68f,.37f));
            Light->SetIntensity(Power*2.3f);
            Light->SetAttenuationRadius(560);
            Light->SetCastShadows(false);
            Light->RegisterComponent();
        }

        void Bench(int X,int Y,int Width)
        {
            Box(TEXT("wood"),X,Y,92,86,Width,9,true);
            for (int Dx:{-34,34}) for (int Dy:{-1,1})
                Box(TEXT("steel"),X+Dx,Y+Dy*(Width/2-8),44,7,7,88,true);
            Box(TEXT("dark"),X,Y,29,78,Width-10,5);
        }

        void Sprout(int X,int Y,int Z)
        {
            for (int Side:{-1,1})
                Box(TEXT("bone"),X,Y+Side*9,Z,3,10,28,false,FRotator(0,0,Side*42));
            Box(TEXT("bone"),X,Y,Z+19,3,9,16,false,FRotator(0,0,45));
        }
    };
}

void ASeedLab::BuildStation()
{
    using namespace SeedWorkshop;
    FKit K(this);
    if (SiteIndex>=0)
    {
        K.Box(TEXT("wood"),0,0,26,80,105,88,true);
        K.Box(TEXT("oxblood"),0,0,76,85,111,14,true);
        for (int Side:{-1,1})
        {
            K.Box(TEXT("steel"),0,Side*40,40,86,6,87);
            K.Box(TEXT("brass"),Side*43,0,70,4,18,14);
            K.Sprout(Side*42,0,31);
        }
        K.Box(TEXT("dark"),-30,38,109,5,5,104,true);
        auto* Flag=Group(GetWorld(),GetActorLocation());
        FKit F(Flag);
        F.Box(TEXT("amber_arc"),-30,38,162,13,13,19);
        F.Box(TEXT("oxblood"),-30,12,135,4,50,34);
        for (int I=0;I<=SiteIndex;++I) F.Box(TEXT("bone"),-30,I*10,135,6,5,20);
        Lab->Markers[SiteIndex]=Flag;
        return;
    }
    if (bHatch)
    {
        K.Box(TEXT("dark"),-12,0,145,10,144,95,true);
        K.Box(TEXT("canvas"),6,0,197,59,160,6,false,FRotator(-14,0,0));
        K.Box(TEXT("wood"),4,0,101,54,158,8,true);
        for (int Y=-56;Y<=56;Y+=28)
        {
            K.Box(TEXT("oxblood"),9,Y,80,35,25,34,true);
            K.Box(TEXT("brass"),27,Y,84,3,14,4);
        }
        K.Sprout(-5,0,140);
        K.Box(TEXT("amber_arc"),-3,0,182,5,118,3);
        return;
    }
    K.Bench(0,0,154);
    K.Box(TEXT("ink"),0,0,65,68,138,46,true);
    K.Box(TEXT("steel"),-22,0,117,9,8,40);
    K.Box(TEXT("dark"),-21,0,138,12,66,42,true);
    K.Box(TEXT("amber_arc"),-14,0,138,2,59,34);
    K.Sprout(-12,0,130);
    for (int I=0;I<4;++I) K.Box(TEXT("ink"),12+I*4,0,98,3,44,2);
    // Paired samples stay outside the central terminal trace.
    K.Box(TEXT("steel"),0,-51,99,52,36,5);
    for (int I=-1; I<=1; ++I)
    {
        int X=I*15;
        K.Box(TEXT("bone"),X,-51,110,11,13,19);
        K.Box(TEXT("dark"),X,-51,121,12,14,4);
        K.Box(I ? TEXT("brass") : TEXT("oxblood"),X,-44,111,8,1,8);
    }
    K.Box(TEXT("dark"),3,52,112,21,23,3);
    K.Box(TEXT("amber_arc"),6,52,114,9,14,1);
    K.Box(TEXT("bone"),-7,52,101,26,25,7);
    K.Box(TEXT("bone"),-16,52,119,7,8,39);
    K.Box(TEXT("steel"),-2,52,132,12,12,33,false,FRotator(27,0,0));
    K.Box(TEXT("dark"),8,52,147,8,8,11);
}

void ASeedLab::Furnish()
{
    using namespace SeedWorkshop;
    FVector Origin=GetActorLocation()-FVector(0,185,0);
    FKit K(Group(GetWorld(),Origin));
    K.Box(TEXT("shop_floor"),0,0,-9,800,1200,18,true);
    for (int X:{-391,391}) K.Box(TEXT("concrete_dark"),X,0,-79,15,1190,132,true);
    for (int Y:{-587,587}) K.Box(TEXT("concrete_dark"),0,Y,-79,778,15,132,true);
    for (int Y:{-595,-300,0,300,595})
        for (int X:{-390,0,390}) K.Box(TEXT("concrete_dark"),X,Y,-82,22,22,156,true);
    for (int Y:{-193,-7}) K.Box(TEXT("ochre"),0,Y,1,790,5,1);
    K.Box(TEXT("tread"),517,-100,-32,250,198,9,true,FRotator(-13,0,0));
    // West workshop and through aisle. Both ends are open for traversal.
    for (int X:{-395,395})
    {
        K.Box(TEXT("bone"),X,-400,165,12,400,330,true);
        K.Box(TEXT("bone"),X,135,165,12,270,330,true);
        K.Box(TEXT("bone"),X,-100,298,12,200,64,true);
        for (int Y:{-400,135})
            K.Box(TEXT("oxblood"),X,Y,77,16,Y<0?400:270,59);
        for (int Y=-590;Y<265;Y+=20)
            if (Y< -200 || Y>0) K.Box(TEXT("zinc"),X,Y,213,15,2,210);
        for (int Y:{-595,-200,0,265})
            K.Box(TEXT("dark"),X,Y,162,19,13,324,true);
        for (int Y:{375,485,595})
        {
            const int H=336-(Y-265)*27/100;
            K.Box(TEXT("dark"),X,Y,H*.5,12,9,H,true);
        }
        K.Box(TEXT("concrete"),X,433,25,14,328,50,true);
    }
    K.Box(TEXT("bone"),0,-596,165,784,12,330,true);
    K.Box(TEXT("oxblood"),0,-596,77,790,16,59);
    K.Box(TEXT("dark"),0,-165,338,848,900,17,true);
    for (int Y=-592;Y<280;Y+=31) K.Box(TEXT("zinc"),0,Y,348,839,4,4);
    K.Box(TEXT("ink"),-83,-236,378,160,315,68);
    for (int I=0;I<6;++I) K.Box(TEXT("steel"),0,-236,354+I*10,12,306,4);
    K.Box(TEXT("zinc"),-83,-236,416,183,335,9);
    K.Box(TEXT("canvas"),454,-100,271,137,264,7,false,FRotator(-10,0,0));
    K.Box(TEXT("canvas"),520,-100,253,6,266,22);
    for (int Y:{-221,21}) K.Box(TEXT("dark"),459,Y,263,140,7,7,false,FRotator(-10,0,0));
    K.Lamp(422,-100,308,1100);
    // Painted lips and amber strip echo the adjoining warehouse canopy.
    K.Box(TEXT("oxblood"),524,-100,248,3,267,7);
    K.Box(TEXT("amber_arc"),517,-100,241,5,218,2);
    for (int Y:{-208,8}) K.Box(TEXT("brass"),462,Y,-12,115,6,2,false,FRotator(-13,0,0));
    K.Box(TEXT("tread"),-545,-100,-62,325,194,9,true,FRotator(21,0,0));
    for (int Side:{-1,1})
    {
        int Y=Side<0?-558:235;
        K.Box(TEXT("zinc"),407,Y,168,9,10,335);
        for (int Z:{36,143,297}) K.Box(TEXT("dark"),409,Y,Z,15,15,6);
    }
    // Coil of irrigation hose, valve, delivery crates and sorting shelf.
    for (int I=0;I<16;++I)
    {
        const float Angle=I*PI/8;
        K.Box(TEXT("patina"),416,132+32*FMath::Cos(Angle),99+32*FMath::Sin(Angle),
              13,9,14,false,FRotator(0,0,-I*22.5));
    }
    K.Box(TEXT("patina"),416,164,62,10,8,78);
    K.Box(TEXT("brass"),416,164,24,13,12,15);
    for (int I=0;I<3;++I)
    {
        const int Y=I==1?328:254, Z=I==2?41:-7;
        K.Box(TEXT("wood"),455,Y,Z,59,68,47,true);
        for (int H:{-18,18}) K.Box(TEXT("rust"),486,Y,Z+H,5,71,6);
        for (int D:{-28,28}) K.Box(TEXT("steel"),489,Y+D,Z,3,4,46);
        K.Box(TEXT("paper"),486,Y,Z,2,25,11);
    }
    for (int Z:{155,214})
    {
        K.Box(TEXT("wood"),349,-406,Z,44,272,6);
        for (int I=0;I<6;++I)
        {
            K.Box(I%2?TEXT("olive"):TEXT("rust"),347,-510+I*39,Z+17,32,32,28);
            K.Box(TEXT("paper"),330,-510+I*39,Z+17,2,17,7);
        }
    }
    K.Lamp(0,90,311,4600);
    K.Lamp(-137,-375,311,3200);
    K.Box(TEXT("oxblood"),404,133,188,5,80,86);
    K.Sprout(409,133,182);
    // Glazed lean-to with rafters, sill, supply lines and trays.
    Farmstead::LabWindows(K.Actor);
    K.Box(TEXT("concrete"),0,595,27,791,12,54,true);
    for (int X=-390;X<=390;X+=130)
    {
        K.Box(TEXT("dark"),X,595,127,8,12,254,true);
        K.Box(TEXT("steel"),X,435,293,9,351,12,false,FRotator(0,0,15));
    }
    for (int Y:{281,560}) K.Box(TEXT("brass"),0,Y,222,780,6,6);
    K.Box(TEXT("dark"),0,470,88,650,145,21,true);
    for (int X=-320;X<=320;X+=80) K.Box(TEXT("steel"),X,470,40,7,140,80,true);
    K.Box(TEXT("wood"),0,470,31,645,141,6);
    K.Box(TEXT("brass"),0,396,85,646,4,4);
    for (int X:{-212,0,212}) K.Box(TEXT("paper"),X,394,87,38,3,13);
    K.Box(TEXT("bark"),0,470,98,642,138,4);
    for (int X=-320;X<=320;X+=40) K.Box(TEXT("steel"),X,470,101,3,144,7);
    for (int Y=400;Y<=540;Y+=35) K.Box(TEXT("steel"),0,Y,101,650,3,7);
    K.Lamp(0,470,241,1900);
    // Receiving bench, deep sink, cold lockers and catalogue drawers.
    K.Bench(204,-419,264);
    K.Box(TEXT("zinc"),204,-470,103,70,105,12);
    K.Box(TEXT("ink"),204,-470,110,59,95,3);
    K.Box(TEXT("steel"),174,-471,126,6,6,48);
    K.Box(TEXT("steel"),184,-471,149,26,6,5);
    auto* Supplies=GetWorld()->GetSubsystem<UCitySupplies>();
    // Both banks face the central aisle (+X). The original solid cases still
    // stop the player and support the contents when the front slides out.
    auto Storage=[&](FVector Center,FVector2D Size,bool Door,ECitySupply Kind,int Count)
    {
        if (Supplies)
            Supplies->PlaceStorage(K.Actor,FTransform(FRotator(0,180,0),Origin+Center),Size,Door,Kind,Count);
    };
    for (int Y:{-525,-420})
    {
        K.Box(TEXT("patina"),-330,Y,111,102,99,222,true);
        Storage(FVector(-277,Y,111),FVector2D(94,210),true,Y==-525?ECitySupply::Water:ECitySupply::Medkit,1);
    }
    K.Box(TEXT("wood"),-345,166,74,80,290,148,true);
    // The recovered varieties still require their field samples. Only the
    // two starter seeds are kept in the general catalogue.
    const FRandomStream Catalogue(423);
    for (int I=0;I<6;++I)
    {
        const int Filled=Catalogue.RandRange(0,5);
        for (int J=0;J<6;++J)
            Storage(FVector(-303,46+I*47,15+J*23),FVector2D(44,20),false,
                I%2?ECitySupply::CabbageSeed:ECitySupply::CarrotSeed,J==Filled?1:0);
    }
    // Keep the archive labels stationary and clear of the top row's travel.
    K.Box(TEXT("wood"),-316,166,157,8,290,18);
    auto* Table=LoadObject<UDataTable>(nullptr,TEXT("/Game/0_/Data/DT_Plants.DT_Plants"));
    for (int I=0;I<3;++I)
    {
        auto* Sample=Group(GetWorld(),Origin);
        Samples[I]=Sample;
        FKit V(Sample);
        V.Box(TEXT("glass"),204,-385+I*30,111,22,22,29);
        V.Box(TEXT("oxblood"),204,-385+I*30,128,25,25,5);
        V.Box(TEXT("straw"),204,-385+I*30,104,15,15,13);
        Sample->SetActorHiddenInGame(true);
        auto* Tray=Group(GetWorld(),Origin);
        Display[I]=Tray;
        FKit D(Tray);
        D.Box(TEXT("paper"),-311,70+I*94,157,3,33,14);
        if (const auto* Row=Table?Table->FindRow<FPlantConfig>(Crops[I].Row,TEXT("Nursery")):nullptr)
        {
            if (auto* Mesh=Row->GrowingMesh.LoadSynchronous())
            {
                const FBox Bounds=Mesh->GetBoundingBox();
                const double Scale=30./FMath::Max(1.,Bounds.GetSize().GetMax());
                for (int X=0;X<5;++X) for (int Y=0;Y<4;++Y)
                    D.Box(TEXT("crop"),-300+I*220+X*40,417+35*Y,101-Bounds.Min.Z*Scale,
                          Scale*100,Scale*100,Scale*100,false,FRotator::ZeroRotator,Mesh);
            }
        }
        Tray->SetActorHiddenInGame(true);
    }
}
