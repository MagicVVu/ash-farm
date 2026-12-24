#include "CitySupplyArt.h"
#include "CitySupplies.h"
#include "FieldWeaponInfo.h"
#include "MotorCoachwork.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace CitySupplyArt
{
namespace
{
using V=FVector;
enum ESurface
{
    Ink, Paper, Gold, Orange, Blue, Leaf, Olive, Wheat, Zinc, Brass, Wood, Steel, Red, Indigo, Linen
};

UMaterialInterface* Surface(int Index)
{
    static const TCHAR* Names[]={
        TEXT("ink"),TEXT("paper"),TEXT("old_paint"),TEXT("orange"),TEXT("blue"),
        TEXT("leaf"),TEXT("olive"),TEXT("straw"),TEXT("zinc"),TEXT("brass"),TEXT("wood"),
        TEXT("steel"),TEXT("berry"),TEXT("iris"),TEXT("linen")};
    static_assert(UE_ARRAY_COUNT(Names)==Linen+1);
    const TCHAR* Folder=Index>=Red?TEXT("Farmstead"):TEXT("Warehouse/Greyline/Materials");
    const FString Path=FString::Printf(TEXT("/Game/0_/%s/M_%s.M_%s"),Folder,Names[Index],Names[Index]);
    return LoadObject<UMaterialInterface>(nullptr,*Path);
}

// Bake the wrapper, its markings and its contents together. The same mesh
// is shared by every instance of the item in the streamed rooms.
struct FGoods : AshMotorArt::FCoach
{
    void Bottle(bool bOpen=false)
    {
        // Blown shoulder and three recessed grip rings below the label.
        Loft(Blue,{{{0,0,0},3.6,3.6},{{0,0,.65},4.4,4.4},{{0,0,1.7},4.4,4.4},
            {{0,0,2},4,4},{{0,0,2.4},4.35,4.35},{{0,0,3.8},4.35,4.35},
            {{0,0,4.2},4,4},{{0,0,4.6},4.35,4.35},{{0,0,6},4.35,4.35},
            {{0,0,6.4},4,4},{{0,0,6.8},4.35,4.35},{{0,0,16},4.35,4.35},
            {{0,0,17.5},4.5,4.5},{{0,0,18.4},4.36,4.36},{{0,0,20},3.4,3.4},
            {{0,0,21.8},1.85,1.85},{{0,0,23},1.85,1.85}},V::ForwardVector,V::RightVector);
        Rod(Linen,{0,0,8},{0,0,15.7},4.47,16);
        Rod(Indigo,{0,0,8.45},{0,0,9.4},4.52,16);
        Rod(Linen,{0,0,22.3},{0,0,22.9},2.16,16);
        if (bOpen) Rod(Ink,{0,0,23},{0,0,23.06},1.49,16);
        else Rod(Indigo,{0,0,22.9},{0,0,25.2},2.3,12,.96);
        // Water drop on the white sleeve, facing the aisle.
        Loft(Indigo,{{{-4.45,0,9.9},.2,.4},{{-4.34,0,10.55},.36,1.42},
            {{-4.34,0,11.8},.4,1.63},{{-4.38,0,13.3},.32,.92},{{-4.45,0,15},.17,.1}},
            V::ForwardVector,V::RightVector,10);
    }

    void BiscuitPack()
    {
        Loft(Orange,{{{0,-10,1.9},5.6,.16},{{0,-8,2},4.7,1.88},
            {{0,-6,2.2},4.95,2.2},{{0,6.5,2.2},4.95,2.2},
            {{0,8,2},4.7,1.88},{{0,10,1.9},5.6,.16}},V::ForwardVector,V::UpVector,16,.32);
        for (int S:{-1,1})
        {
            Panel(Gold,{0,S*10.25,1.9},{11.2,1,.45},1);
            for (int I=-4;I<=4;++I) Panel(Orange,{I*1.15,S*10.25,2.12},{.44,.88,.17});
            Panel(Red,{0,S*5.3,2.23},{9.98,1.95,4.49},1);
            Panel(Paper,{0,S*5.6,4.5},{8,.32,.11});
        }
        // Embossed shortbread seal on the face seen from above.
        Rod(Paper,{0,0,4.1},{0,0,4.63},3.92,12,.96);
        Rod(Gold,{0,0,4.63},{0,0,4.88},3.11,12,.98);
        for (int A=0;A<5;++A)
        {
            const V P=FRotator(0,A*72,0).Vector()*1.7;
            Rod(Wheat,P+V(0,0,4.88),P+V(0,0,4.95),.36,6);
        }
    }

    void Fruit()
    {
        // Dished crown and a tapered leaf with its centre vein.
        Loft(Red,{{{0,0,0},1.8,1.85},{{0,0,.28},2.74,2.6},{{0,0,2},4.15,4.2},
            {{0,0,4.7},4.95,4.76},{{0,0,6.54},4.83,4.76},{{0,0,8},3.8,3.85},
            {{0,0,8.65},2.5,2.45},{{0,0,8.58},1.76,1.75},{{0,0,7.74},.54,.54}},
            V::ForwardVector,V::RightVector);
        Rod(Wood,{0,0,7.55},{-.63,.76,10.95},.33,8,.7);
        Loft(Leaf,{{{-.4,.45,9.72},.12,.11},{{-.55,1.78,10.37},1.13,.23},
            {{-.64,3.13,10.65},1.29,.28},{{-.4,5,10.26},.12,.1}},
            V(.92,0,.392),V(-.392,0,.92),8);
        Rod(Olive,{-.6,.55,9.8},{-.73,3.2,10.91},.1,6,.7);
    }

    void Loaf()
    {
        Loft(Gold,{{{0,-12.8,4},1.4,1.26},{{0,-12.1,4.1},3.67,3.09},
            {{0,-9.65,4.55},5.6,4.46},{{0,-6.1,4.7},6.34,4.7},
            {{0,6,4.7},6.34,4.7},{{0,9.65,4.55},5.6,4.46},
            {{0,12.1,4.1},3.67,3.09},{{0,12.8,4},1.4,1.26}},V::ForwardVector,V::UpVector,16,.8);
        // Slanted flour-coloured splits follow the curve of the crust.
        for (int I=-1;I<=1;++I)
        {
            const double Y=I*5.;
            Loft(Paper,{{{-5,Y-1.9,7.75},.14,.17},{{-3.4,Y-1.2,8.86},.7,.32},
                {{0,Y,9.32},1.03,.41},{{3.4,Y+1.2,8.86},.79,.32},{{5,Y+1.9,7.75},.13,.14}},
                V::RightVector,V::UpVector,8);
        }
    }

    // Greyline grain stamp. The same insignia goes on the sewn sack and
    // the salvage box, with no additional text component or decal projector.
    void Grain(V Origin,double Scale)
    {
        const V Up(0,0,Scale);
        Rod(Gold,Origin-Up*4.4,Origin+Up*3.86,.19*Scale,6);
        for (int I=-1;I<=1;++I)
            for (int S:{-1,1})
            {
                const V P=Origin+Up*(I*2.-.93);
                Draped(Gold,P,P+V(0,2.14*S,1.95)*Scale,.56*Scale,.38*Scale,6);
            }
    }

    void Sack()
    {
        Loft(Paper,{{{0,0,0},5.9,8.5},{{0,0,1.1},7.56,10.4},{{0,0,4.8},7.85,10.6},
            {{0,0,17.95},7.57,10.24},{{.25,0,21.1},5.3,9.63},
            {{.27,0,23},1.76,10.33},{{.68,0,24.6},.53,11.2}},V::ForwardVector,V::RightVector,16,.49);
        Panel(Leaf,{.67,0,24.88},{1.34,22.7,1.22},1);
        for (int I=-5;I<=5;++I) Panel(Paper,{-.023,I*1.86,24.81},{.16,.93,.26});
        Rod(Leaf,{-7.2,0,12},{-8,0,12},5.42,16);
        Grain({-8.16,0,12},1);
        for (int S:{-1,1}) Panel(Orange,{-7.2,S*6.97,11.45},{1.04,.66,12});
    }

    void Harvest(ECitySupply Kind)
    {
        if (Kind==ECitySupply::Corn)
        {
            Rod(Wheat,{0,0,0},{0,0,17},2.5,12,.67);
            for (int J=0; J<12; ++J)
                for (int I=0; I<10; ++I)
                {
                    const V P=FRotator(0,36.*I,0).Vector()*(2.25-J*.055)+V(0,0,J*1.28+1.5);
                    Rod(Gold,P,P+V(0,0,1.08),.66,6);
                }
            for (int I=0; I<4; ++I)
                Draped(Leaf,{0,0,0},FRotator(0,I*90.,0).Vector()*3.5+V(0,0,7.+I),1.6,.65,6);
        }
        else if (Kind==ECitySupply::Cabbage)
        {
            Loft(Leaf,{{{0,0,0},2,2},{{0,0,2},5,5},{{0,0,6},6.6,6.6},{{0,0,10},5.1,5.1},{{0,0,12},2.1,2.1}},
                V::ForwardVector,V::RightVector);
            for (int I=0; I<8; ++I)
            {
                const V D=FRotator(0,I*45.,0).Vector();
                Loft(I%2?Olive:Leaf,{{D*2.+V(0,0,.4),1,1},{D*5.+V(0,0,3),1.1,2.8},
                    {D*6.+V(0,0,6),1.25,3.1},{D*4.7+V(0,0,10.),.65,2.5},{D*2.+V(0,0,12),.4,.7}},
                    D,V::CrossProduct(V::UpVector,D),8);
            }
        }
        else if (Kind==ECitySupply::Potato)
        {
            Loft(Wheat,{{{0,0,0},1.7,2.4},{{.3,0,1},3.2,4.7},{{0,0,3.4},3.9,5.9},
                {{-.3,.4,5.1},3.5,5.1},{{0,.6,6.8},1.65,2.85}},V::ForwardVector,V::RightVector,12);
            for (int I=-1; I<=1; ++I) Rod(Brass,{-3.25,I*1.6,4.1},{-3.87,I*1.6,4.45},.27,6);
        }
        else
        {
            const bool Carrot=Kind==ECitySupply::Carrot;
            const double Z=Carrot?16.:10.;
            if (Carrot) Rod(Orange,{0,0,0},{0,0,Z},.38,12,7.);
            else Loft(Red,{{{0,0,0},.4,.4},{{0,0,3},2,2},{{0,0,6},4.5,4.5},{{0,0,9},4.,4.},
                {{0,0,Z},1.6,1.6}},V::ForwardVector,V::RightVector,12);
            for (int I=-2; I<=2; ++I)
            {
                const V P(double(I%2),1.55*I,Z+6.-FMath::Abs(I));
                Rod(Olive,{0,0,Z-1},P,.24,6);
                Draped(I%2?Leaf:Olive,V(0,0,Z)+.48*(P-V(0,0,Z)),P,.92,.56,6);
            }
        }
    }

    void SeedPacket(bool Carrot)
    {
        // Folded kraft envelope with a coloured crop stamp and a crimped seam.
        Panel(Wheat,{0,0,1},{15,22,2},.96);
        Panel(Paper,{0,0,2},{13,18,.4},1);
        Panel(Leaf,{0,7,2.3},{13,3,.4},1);
        for (int S:{-1,1}) Panel(Brass,{0,S*10.6,1},{14,.7,2.2},1);
        if (Carrot)
        {
            Rod(Orange,{-4,-4,2.6},{2,1,2.6},.4,10,5.);
            for (int I=-1;I<=1;++I) Rod(Leaf,{2,1,2.9},{4.+I,4.-I,2.9},.45,8,1.6);
        }
        else
        {
            Rod(Olive,{0,-1,2.2},{0,-1,2.9},4.6,12);
            for (int I=-1;I<=1;++I)
                Rod(Leaf,{I*2.,-1,2.9},{I*2.,-1,3.2},2.35,10);
        }
    }

    void Rounds(ECitySupply Kind)
    {
        const bool Rocket=Kind==ECitySupply::Rocket;
        const bool Pistol=Kind==ECitySupply::Ammo50AE;
        const int Stripe=Rocket?Orange:Pistol?Blue:Gold;
        Panel(Olive,{0,0,4.35},{14,23.2,8.7},1);
        Panel(Ink,{0,0,8.45},{14.26,23.46,.7},1);
        Panel(Leaf,{0,0,9.13},{14.66,24,1.26},1);
        for (int S:{-1,1})
        {
            Panel(Zinc,{-7.29,S*7.9,7.02},{.7,2.8,4.65},1);
            Panel(Brass,{-7.53,S*7.9,5.7},{.56,1.96,1.4});
            Panel(Stripe,{0,S*7.9,9.9},{13,2.5,.34},1);
        }
        Panel(Stripe,{-7.07,0,4.76},{.26,9.5,4.9});
        if (Rocket)
        {
            // Raised rocket emblem on the lid of the sealed orange-band case.
            Rod(Zinc,{0,-4.9,10.2},{0,2.5,10.2},1.38,10);
            Rod(Orange,{0,2.5,10.2},{0,5.8,10.2},1.48,10,.12);
            Panel(Zinc,{0,-4.15,10.1},{5.5,1.6,.64});
            return;
        }
        for (int I=-1;I<=1;++I)
        {
            const double Y=I*2.21;
            Rod(Ink,{-7.13,Y,3.18},{-7.13,Y,6.35},.54,6,.64);
            if (Pistol)
            {
                Rod(Brass,{-2.4,Y,10.18},{1.,Y,10.18},.91,10);
                Rod(Orange,{1.,Y,10.18},{2.4,Y,10.18},.83,10,.55);
                continue;
            }
            Rod(Brass,{-3.5,Y,10.18},{1.2,Y,10.18},.73,10);
            Rod(Brass,{1.2,Y,10.18},{1.98,Y,10.18},.73,10,.6);
            Rod(Orange,{1.98,Y,10.18},{3.78,Y,10.18},.44,10,.24);
        }
    }

    void Medkit()
    {
        // A zip case with a white first-aid mark on both visible faces.
        Panel(Olive,{0,0,3},{14,22,6},1);
        Panel(Ink,{0,0,5.6},{14.4,22.4,.8},1);
        Panel(Orange,{0,0,7},{14,22,2.2},1);
        for (int Side : {-1,1}) Panel(Olive,{0,Side*8.,8.24},{14,1.7,.3});
        Panel(Linen,{0,0,8.25},{9,3,.4});
        Panel(Linen,{0,0,8.27},{3,9,.42});
        Panel(Linen,{-7.1,0,2.8},{.4,5,1.6});
        Panel(Linen,{-7.13,0,2.8},{.42,1.6,4.5});
        Panel(Brass,{-7.32,-8,5.1},{.6,2.1,2});
    }

    void SalvageCase()
    {
        Panel(Wood,{0,0,26.5},{54,90,49},1);
        Panel(Ink,{0,0,48.2},{55.4,91.5,2},1);
        for (double Z:{3.,53.})
            Panel(Steel,{0,0,Z},{60,96,6},1);
        for (int S:{-1,1})
        {
            Panel(Olive,{0,S*34.,27},{58,10,51},1);
            Panel(Orange,{-29,S*34.,41},{1,10,7},1);
            Panel(Zinc,{-29,S*34.,46},{1.8,5,12},1);
            Panel(Ink,{0,S*45.,33},{25,2,10});
            Rod(Brass,{-9,S*46.4,34},{9,S*46.4,34},1.25,8);
        }
        Panel(Ink,{-27.3,0,27},{1.4,31,26},1);
        Grain({-28.48,0,27},2.25);
    }
};

const TCHAR* WeaponMesh(ECitySupply Kind)
{
    switch (Kind)
    {
        case ECitySupply::Rifle: return FieldWeapons::Get(EFieldWeapon::Rifle).Asset;
        case ECitySupply::Laser: return FieldWeapons::Get(EFieldWeapon::Laser).Asset;
        case ECitySupply::DesertEagle: return FieldWeapons::Get(EFieldWeapon::DesertEagle).Asset;
        case ECitySupply::Launcher: return FieldWeapons::Get(EFieldWeapon::Launcher).Asset;
        default: return nullptr;
    }
}

UStaticMesh* Model(ECitySupply Kind)
{
    static TMap<ECitySupply,TWeakObjectPtr<UStaticMesh>> Cache;
    if (auto* Part=Cache.FindRef(Kind).Get()) return Part;
    UStaticMesh* Part=nullptr;
    if (const TCHAR* Name=WeaponMesh(Kind))
    {
        const FString Path=FString::Printf(TEXT("/Game/0_/Combat/Arsenal/SM_FP_%s.SM_FP_%s"),Name,Name);
        Part=LoadObject<UStaticMesh>(nullptr,*Path);
    }
    else
    {
        FGoods Art;
        switch (Kind)
        {
            case ECitySupply::Water: Art.Bottle(); break;
            case ECitySupply::Crackers: Art.BiscuitPack(); break;
            case ECitySupply::Apple: Art.Fruit(); break;
            case ECitySupply::Bread: Art.Loaf(); break;
            case ECitySupply::Rice: Art.Sack(); break;
            case ECitySupply::Ammo556: case ECitySupply::Ammo50AE: case ECitySupply::Rocket:
                Art.Rounds(Kind); break;
            case ECitySupply::Medkit: Art.Medkit(); break;
            case ECitySupply::CarrotSeed: Art.SeedPacket(true); break;
            case ECitySupply::CabbageSeed: Art.SeedPacket(false); break;
            case ECitySupply::Carrot: case ECitySupply::Cabbage: case ECitySupply::Potato:
            case ECitySupply::Corn: case ECitySupply::Beet: Art.Harvest(Kind); break;
            default: return nullptr;
        }
        Part=Art.Bake(Surface);
    }
    Cache.Add(Kind,Part);
    return Part;
}

V Attach(AActor* Owner,UStaticMesh* ModelMesh,bool Weapon)
{
    if (!ensure(ModelMesh)) return V::ZeroVector;
    // The kit is authored muzzle-forward, with a wrist pivot. Rotate it
    // flat before measuring so the side of the gun rests on the worktop.
    const FQuat Turn=Weapon?FRotator(0,90,-90).Quaternion():FQuat::Identity;
    const FBox Bounds=ModelMesh->GetBoundingBox().TransformBy(FTransform(Turn));
    const V Size=Bounds.GetSize();
    const double Scale=Weapon?FMath::Min(1.,FMath::Min3(22./Size.X,86./Size.Y,10./Size.Z)):1.;
    const V Offset=V(0,0,Bounds.GetExtent().Z)-Bounds.GetCenter();
    auto* Part=NewObject<UStaticMeshComponent>(Owner,NAME_None,RF_Transient);
    Part->SetupAttachment(Owner->GetRootComponent());
    Part->SetStaticMesh(ModelMesh);
    Part->SetRelativeTransform(FTransform(Turn,Offset*Scale,V(Scale)));
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    Part->SetAffectDistanceFieldLighting(false);
    Part->SetVisibleInRayTracing(false);
    Part->RegisterComponent();
    return Size*Scale;
}
}

FVector Build(AActor* Item,ECitySupply Kind)
{
    return Attach(Item,Model(Kind),WeaponMesh(Kind)!=nullptr);
}

UStaticMesh* WarmFood(int32 Slot)
{
    ECitySupply Kind;
    return FCitySupplyInfo::FindFood(FCitySupplyInfo::Food(Slot).Id,&Kind) ? Model(Kind) : nullptr;
}

void InHand(UStaticMeshComponent* Part,FName Id,bool bOpenBottle)
{
    ECitySupply Kind;
    if (!Part || !FCitySupplyInfo::FindFood(Id,&Kind)) return;
    auto* Mesh=Model(Kind);
    const bool Open=bOpenBottle && Kind==ECitySupply::Water;
    if (Open)
    {
        static TWeakObjectPtr<UStaticMesh> Bottle;
        if (!Bottle.IsValid())
        {
            FGoods Art;
            Art.Bottle(true);
            Bottle=Art.Bake(Surface);
        }
        Mesh=Bottle.Get();
    }
    if (!Mesh || Part->GetStaticMesh()==Mesh) return;
    Part->SetStaticMesh(Mesh);
    const FBox Bounds=(Open?Model(Kind):Mesh)->GetBoundingBox();
    const double Scale=FMath::Min(1.,14./Bounds.GetSize().Y);
    // Match the grip pivot used by the knife and the Touch right hand.
    const V Centre(3.,-1.,3.+Bounds.GetExtent().Z*Scale*.39);
    Part->SetRelativeLocationAndRotation(Centre-Bounds.GetCenter()*Scale,FRotator::ZeroRotator);
    Part->SetRelativeScale3D(V(Scale));
}

void AddCase(AActor* Stand)
{
    static TWeakObjectPtr<UStaticMesh> Cached;
    if (!Cached.IsValid())
    {
        FGoods Art;
        Art.SalvageCase();
        Cached=Art.Bake(Surface);
    }
    Attach(Stand,Cached.Get(),false);
    auto* Box=NewObject<UBoxComponent>(Stand);
    Box->SetupAttachment(Stand->GetRootComponent());
    Box->InitBoxExtent(V(30,48,28));
    Box->SetRelativeLocation(V(0,0,28));
    Box->SetCollisionProfileName(TEXT("BlockAllDynamic"));
    Box->SetGenerateOverlapEvents(false);
    Box->SetCanEverAffectNavigation(false);
    Box->RegisterComponent();
}
}
