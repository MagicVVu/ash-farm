#include "StoreyPlan.h"
#include "StoreyDressing.h"
#include "CitySupplies.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace Storeys
{
namespace
{
struct FFitOut
{
    AActor* Owner;
    UStaticMesh* Cube;
    TMap<FString,UInstancedStaticMeshComponent*> Groups;
    const FBuilding& House;
    const FStop& Level;
    const int32 Index;
    double D,W,H;

    FFitOut(AActor* A,const FBuilding& Building,int32 Floor)
        : Owner(A),Cube(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"))),
          House(Building),Level(Building.Stops[Floor]),Index(Floor),
          D(Level.Depth*.5),W(Level.Width*.5),H(Level.Height) {}

    void B(const char* Material,double X,double Y,double Z,double L,double Width,double Height,
           bool Solid=false,double Yaw=0,double Pitch=0)
    {
        if (FMath::Min3(L,Width,Height)<=.01) return;
        const FString Mat=ANSI_TO_TCHAR(Material);
        auto*& Part=Groups.FindOrAdd(Mat+(Solid?TEXT("+"):TEXT("-")));
        if (!Part)
        {
            Part=NewObject<UInstancedStaticMeshComponent>(Owner);
            Part->SetupAttachment(Owner->GetRootComponent());
            Part->SetStaticMesh(Cube);
            if (Mat==TEXT("ramp")) Part->SetVisibility(false);
            else
            {
                const FString Path=FString::Printf(TEXT("/Game/0_/Farmstead/M_%s.M_%s"),*Mat,*Mat);
                Part->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,*Path));
            }
            Part->SetCollisionProfileName(Solid?TEXT("BlockAll"):TEXT("NoCollision"));
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(Solid && Mat!=TEXT("ramp"));
            Part->SetAffectDistanceFieldLighting(false);
            Part->SetVisibleInRayTracing(false);
        }
        Part->AddInstance(FTransform(FRotator(Pitch,Yaw,0),FVector(X,Y,Z),FVector(L,Width,Height)/100.));
    }

    void Label(const FString& Caption,double X,double Y,double Z,double Size,double Yaw=180)
    {
        auto* Text=NewObject<UTextRenderComponent>(Owner);
        Text->SetupAttachment(Owner->GetRootComponent());
        Text->SetRelativeLocationAndRotation(FVector(X,Y,Z),FRotator(0,Yaw,0));
        Text->SetWorldSize(Size);
        Text->SetHorizontalAlignment(EHTA_Center);
        Text->SetVerticalAlignment(EVRTA_TextCenter);
        Text->SetTextRenderColor(FColor(255,224,164));
        Text->SetText(FText::FromString(Caption));
        Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Text->SetCastShadow(false);
        Text->RegisterComponent();
    }

    void Light(double X,double Y,double Z,double Radius,double Lumens,bool Cool=false)
    {
        auto* L=NewObject<UPointLightComponent>(Owner);
        L->SetupAttachment(Owner->GetRootComponent());
        L->SetRelativeLocation(FVector(X,Y,Z));
        L->SetMobility(EComponentMobility::Movable);
        L->SetCastShadows(false);
        L->SetAttenuationRadius(Radius);
        L->SetIntensityUnits(ELightUnits::Lumens);
        // Adjacent landings can be resident simultaneously. Keep each
        // practical local to its room, particularly under low ceilings.
        L->SetIntensity(Lumens*.49);
        L->SetLightColor(FLinearColor(Cool?FColor(169,214,240):FColor(255,203,150)));
        L->SetSourceRadius(12);
        L->RegisterComponent();
    }

    void Lift()
    {
        // Walk-through landings keep both halves of the original shop usable.
        // The opaque elevator door only appears in the new upper lobbies.
        const double Top=FMath::Min(245.,H-5);
        B("tread",0,0,1,146,176,2);
        for (const double Side:{-1.,1.})
        {
            B("hazard",0,Side*87,2.4,146,4,.8);
            B("steel",68,Side*86,Top*.5,12,10,Top);
            B("phosphor",61,Side*86,Top*.55,2,4,Top*.65);
            for (int K=0;K<4;++K)
                B("hazard",-62,Side*(15+18*K),2.6,12,8,1,false,-Side*22);
            if (Index)
            {
                B("steel",81,Side*43,(Top-21)*.5,12,84,Top-21,true);
                B("zinc",74,Side*43,(Top-21)*.5,2,75,Top-42);
                B("dark",72,Side*10,(Top-21)*.5,3,8,Top-42);
                B("hazard",72,Side*43,48,2,75,9);
            }
        }
        B("dark",66,0,Top-11,16,181,23,Index>0);
        B("warm",55,0,Top-23,10,128,2);
        B("dark",53,83,119,15,24,44);
        B("screen",44,83,126,4,17,20);
        B("signal",44,83,109,4,10,4);
        Label(FString::Printf(TEXT("LIFT    /    %s    [ E ]"),*House.Deck(Index)),57,0,Top-11,15);
        Light(-35,8,Top-34,394,510,true);
    }

    void Stairs()
    {
        // The floor opening is identical to ny_streetfront.stair_belt.
        // Both 114 cm runs share one 118 cm deep turning landing.
        const bool Last=Index==House.Stops.Num()-1;
        if (Last)
        {
            // Close all three exposed edges of the shaft above the last
            // flight. The only gap is the down run on the right.
            for (double Side:{-1.,1.})
            {
                B("steel",65,Side*119,43,380,6,86,true);
                B("dark",65,Side*115,25,371,2,41);
                B("hazard",65,Side*119,86,380,8,5);
                B("zinc",65,Side*119,101,381,7,6,true);
                for (int K=0;K<5;++K)
                    B("zinc",-122+K*93,Side*119,50,6,10,102);
            }
            B("steel",252,0,50,6,238,100,true);
            B("hazard",252,0,100,9,238,5);
            B("steel",-124,-61,50,6,118,100,true);
            B("hazard",-128,-61,96,5,118,6);
            Label(TEXT("TOP"),-128,-61,69,18);
            return;
        }
        const double Rise=(House.Stops[Index+1].Base.Z-Level.Base.Z)*.5;
        constexpr double Run=254.;
        const double Pitch=FMath::RadiansToDegrees(FMath::Atan2(Rise,Run));
        const double Span=FMath::Sqrt(Run*Run+Rise*Rise);
        const int32 Count=FMath::CeilToInt(Rise/18.);
        B("steel",193.5,0,Rise-6,119,238,12,true);
        B("tread",193,0,Rise+.35,116,234,.7);
        B("concrete_dark",252,0,Rise,6,239,2*Rise,true);
        B("dark",247,0,Rise+92,4,235,64);
        B("honey",244,0,Rise+62,3,190,2);
        Label(House.Deck(Index)+TEXT("  >  ")+House.Deck(Index+1),244,0,Rise+94,20);
        B("concrete_dark",7,0,Rise,257,6,2*Rise,true);
        for (const double Side:{-1.,1.})
        {
            // A single smooth collision ramp avoids camera hops and catches
            // the descending capsule even when it skips a visible tread.
            const double Mid=Rise*(Side<0?.5:1.5);
            B("ramp",7,Side*60,Mid-5*Span/Run,Span,113,10,true,0,-Side*Pitch);
            B("steel",7,Side*60,Mid-9,Span,114,9,false,0,-Side*Pitch);
            for (int32 K=0;K<Count;++K)
            {
                const double X=-120+(K+.5)*Run/Count;
                const double Z=Mid-Side*((K+.5)/Count-.5)*Rise;
                B("tread",X,Side*60,Z-5,Run/Count+.2,113,11);
                B("brass",X+Side*(Run/Count-3)*.5,Side*60,Z+.8,3,109,1);
            }
            B("concrete_dark",65,Side*119,Rise,380,6,2*Rise,true);
            for (int K=0;K<5;++K)
            {
                B("steel",-115+K*89,Side*115,Rise,6,3,2*Rise);
                B("zinc",-115+K*89,Side*112,Mid-Side*(K-1.5)*42,9,3,9);
            }
            B("hazard",7,Side*114,Mid+96,Span,5,10,false,0,-Side*Pitch);
            B("zinc",7,Side*109,Mid+86,Span,5,5,false,0,-Side*Pitch);
            for (int32 I=0;I<4;++I)
            {
                const double X=-106+I*75;
                B("steel",X,Side*112,Mid-Side*(X-7)*Rise/Run+80,4,9,14);
                B("honey",X,Side*115,Mid-Side*(X-7)*Rise/Run+31,19,3,3);
            }
            B("zinc",7,Side*5,Mid+89,Span,4,6,false,0,-Side*Pitch);
        }
        Light(134,0,Rise+165,348,334);
        B("warm",244,0,Rise+148,7,100,4);
        B("dark",-125,0,138,9,16,42);
        B("phosphor",-131,0,141,4,9,14);
        B("hazard",-131,0,127,4,9,5);
        if (Index==0)
        {
            B("dark",-143,0,267,14,231,37);
            B("warm",-151,0,247,11,187,3);
            Label(TEXT("STAIRS    /    UP"),-151,0,267,20);
            Light(-238,-47,198,395,308);
        }
    }

    void Deck(double Z,bool Hole,bool Floor)
    {
        const char* M=Floor?(House.Kind>=2?"concrete":"wood"):"concrete_dark";
        auto Slab=[&](double X,double Y,double SizeX,double SizeY)
        {
            B(M,X,Y,Z,SizeX,SizeY,6,true);
        };
        if (!Hole) { Slab(0,0,2*D,2*W); return; }
        Slab((-D-125)*.5,0,D-125,2*W);
        Slab((D+255)*.5,0,D-255,2*W);
        for (double Side:{-1.,1.}) Slab(65,Side*(W+120)*.5,380,W-120);
    }

    // The city around these rooms is the real street. A strip of interior
    // reveals lets daylight in through the retained facade and its panes.
    void Perimeter()
    {
        const double Sill=FMath::Min(98.,H*.38),Head=H-38;
        for (int32 I=0;I<4;++I)
        {
            const bool End=I<2;
            const double Sign=I%2?1.:-1.;
            const double Length=2*(End?W:D);
            const double Offset=(End?D:W)-6;
            auto Strip=[&](const char* M,double A,double Z,double L,double Depth,double T,bool Solid=false,double In=0)
            {
                const double V=Sign*(Offset-In);
                B(M,End?V:A,End?A:V,Z,End?Depth:L,End?L:Depth,T,Solid);
            };
            const char* Wall=House.Kind==2?"slate":Level.Floor%3==0?"canvas":"bone";
            Strip(Wall,0,Sill*.5,Length,12,Sill,true);
            Strip("steel",0,H-19,Length,12,38,true);
            Strip("wood",0,Sill,Length,21,5,false,3);
            Strip("rust",0,10,Length,4,18,false,7);
            const int32 N=FMath::Max(1,FMath::RoundToInt(Length/336.));
            const double Step=Length/N;
            for (int32 J=0;J<N;++J)
            {
                const double Middle=(J+.5)*Step-Length*.5;
                const double Window=FMath::Min(192.,Step*.66);
                for (double Side:{-1.,1.})
                {
                    Strip(Wall,Middle+Side*(Step+Window)*.25,(Sill+Head)*.5,
                          (Step-Window)*.5,12,Head-Sill,true);
                    Strip("steel",Middle+Side*Window*.5,(Sill+Head)*.5,6,16,Head-Sill);
                }
                Strip("zinc",Middle,(Sill+Head)*.5,4,10,Head-Sill);
                Strip("zinc",Middle,Head-26,Window,10,4);
            }
        }
    }

    int32 RoomUse(int32 Id) const
    {
        // Keep the principal use at the first door. Auxiliary rooms depend
        // on the building's occupants, e.g. wards, dispensary, staff mess.
        static constexpr int32 Aux[][6]={
            {6,7,4,0,5,8},{6,4,1,7,0,5},{6,2,7,5,0,4},{3,6,5,4,7,9},
            {4,6,7,0,1,8},{5,7,6,3,4,0},{6,0,6,7,4,5},{6,7,5,4,3,8},
            {8,9,6,7,1,4},{9,6,4,8,7,1},{10,16,10,3,7,15},{11,2,11,16,0,7},
            {12,5,12,8,10,4},{13,3,16,10,6,7},{14,1,3,7,4,16},{15,3,9,6,10,1},
            {16,5,16,10,7,3}};
        if (Id==0 && Level.Floor!=House.Stops[Index-1].Floor) return House.Style;
        return Aux[House.Style][(House.Seed+Index+Id)%6];
    }

    // Rotate a room's furniture and the objects resting on it together.
    // The furniture instances are floor-local. Pickups use world space.
    void Furnish(const FRoom& Room,double X,double Y,double Yaw)
    {
        const FTransform RoomToFloor(FRotator(0,Yaw,0),FVector(X,Y,0));
        auto Furniture=[&](const char* M,double A,double V,double Z,double L,double U,double T,bool Solid,double Angle)
        {
            const FVector P=RoomToFloor.TransformPosition(FVector(A,V,Z));
            B(M,P.X,P.Y,P.Z,L,U,T,Solid,Yaw+Angle);
        };
        auto Supply=[&](ECitySupply Kind,int32 Quantity,FVector Base,double Angle)
        {
            if (auto* Items=Owner->GetWorld()->GetSubsystem<UCitySupplies>())
            {
                const FTransform Local(FRotator(0,Angle,0),Base);
                Items->Place(Owner,Local*RoomToFloor*Owner->GetActorTransform(),Kind,Quantity);
            }
        };
        auto Storage=[&](FVector Center,double Angle,FVector2D Size,bool Door,ECitySupply Kind,int32 Count)
        {
            if (auto* Items=Owner->GetWorld()->GetSubsystem<UCitySupplies>())
            {
                const FTransform Local(FRotator(0,Angle,0),Center);
                Items->PlaceStorage(Owner,Local*RoomToFloor*Owner->GetActorTransform(),Size,Door,Kind,Count);
            }
        };
        Dress(Room,Furniture,Supply,Storage);
    }

    void Rooms()
    {
        // Side rooms open onto a continuous gallery. Even at the narrowest
        // walk-up there is room to pass between the stair guard and return.
        // Leave 114 cm on either side of the closed 170 cm lift doors.
        // A character must be able to reach rooms beyond the lift as well.
        const double Hall=House.Stairs()?240.:205.;
        const double Depth=W-Hall-27;
        constexpr const char* Names[]={"LAUNDRY","STORES","PHARMACY","RADIO","MESS","LIBRARY",
            "BUNKS","LOUNGE","NURSERY","WATER","OFFICE","WARD","SCHOOL","PRECINCT",
            "TRANSIT","SERVICE","RECORDS"};
        const int32 Seed=House.Seed+Index*391;
        const int32 Count=FMath::Max(1,FMath::RoundToInt((D*2-32)/505.));
        const double Bay=(D*2-32)/Count;
        if (Depth>=210 && Bay>=275)
        {
            for (int32 Side:{-1,1})
            {
                const double Dir=double(Side);
                for (int32 J=0;J<Count;++J)
                {
                    const double X=Bay*(J+.5)-D+16;
                    const int32 Id=J*2+(Side==1);
                    const int32 Use=RoomUse(Id);
                    const char* Paint=Use%3==0?"olive":Use%3==1?"painted":"oxblood";
                    const double Y=Dir*Hall;
                    const double Header=FMath::Min(218.,H-7.);
                    if (J)
                    {
                        const double Edge=X-Bay*.5,Center=Dir*(Hall+Depth*.5+6);
                        B("bone",Edge,Center,H*.5,10,Depth+12,H,true);
                        B(Paint,Edge,Center,40,11,Depth+12,80);
                        B("wood",Edge,Center,81,14,Depth+12,4);
                        B("steel",Edge,Center,7,13,Depth+12,14);
                        // A conduit with a switch box and pinned notices on
                        // the shared partition. Keep all door jambs clear.
                        const double Wire=Dir*(Hall+42);
                        B("steel",Edge,Wire,H-30,15,5,51);
                        B("rust",Edge,Wire,(H+108)*.5,14,3,H-108);
                        B("painted",Edge,Wire,118,22,16,24);
                        B("brass",Edge,Wire,119,23,6,9);
                        if ((Seed+Id)%3)
                        {
                            const double Notice=Dir*(Hall+Depth*.61);
                            B("wood",Edge,Notice,152,14,104,64);
                            B("slate",Edge,Notice,152,16,98,58);
                            for (int K=-1;K<=1;++K)
                            {
                                const double Offset=Notice+K*29;
                                B(K?"paper":"canvas",Edge,Offset,153+K*4,17,25,36);
                                B("rust",Edge,Offset,167+K*4,18,4,4);
                                for (int L=0;L<3;++L)
                                    B("steel",Edge,Offset,149+K*4+L*4,18,17-L*2,1);
                            }
                        }
                    }
                    for (double P:{-1.,1.})
                    {
                        const double U=X+P*(Bay+136)*.25;
                        B("concrete",U,Y,H*.5,(Bay-136)*.5,12,H,true);
                        B(Paint,U,Y-Dir*7,49,(Bay-136)*.5,3,94);
                        B("zinc",U,Y-Dir*9,98,(Bay-136)*.5,3,4);
                        B("steel",X+P*68,Y,Header*.5,6,19,Header);
                    }
                    B(Paint,X,Y,(H+Header)*.5,140,13,H-Header,true);
                    B("warm",X,Y-Dir*8,Header,105,4,3);
                    B("dark",X+114,Y-Dir*7,158,80,4,29);
                    Label(FString::Printf(TEXT("%d%02d"),Level.Floor,Id+1),X+114,Y-Dir*10,158,18,-Dir*90);
                    B("brass",X-106,Y-Dir*7,137,42,3,14);
                    Label(Names[Use],X-106,Y-Dir*10,137,7.6,-Dir*90);
                    const double RoomDepth=FMath::Min(Depth,995.);
                    const double Extra=Depth-RoomDepth;
                    Furnish({Bay-14,RoomDepth,H-6,Use,Level.Floor,Seed+Id*967},
                            X,Dir*(Hall+9+Extra),Dir*90);
                    // Longer bays continue to the outer windows. Leave an
                    // aisle down the middle, including between gate benches
                    // in the two 100 m airport departure halls.
                    if (Extra>330)
                    {
                        const int32 Rows=FMath::FloorToInt((Extra-85)/245);
                        for (int32 Row=0;Row<Rows;++Row)
                        {
                            const double A=220+Row*245;
                            const double YRow=Dir*(Hall+A);
                            for (double P:{-1.,1.})
                            {
                                const double U=X+P*(Bay*.5-103);
                                B("steel",U,YRow,22,147,50,44,true);
                                B("wood",U,YRow+Dir*22,67,151,8,66);
                                for (int K=-1;K<2;++K)
                                {
                                    const char* Fabric=(Row+K+Id)%4?"olive":"rust";
                                    B(Fabric,U+47*K,YRow,47,44,43,7);
                                    B(Fabric,U+47*K,YRow+Dir*15,72,44,8,42);
                                }
                            }
                            if (Row%3==0)
                            {
                                B("warm",X,YRow,H-9,196,19,4);
                                Light(X,YRow,290,520,735,true);
                            }
                        }
                    }
                    B("steel",X,Dir*(Hall+Extra+RoomDepth*.49),H-6,150,26,8);
                    B("warm",X,Dir*(Hall+Extra+RoomDepth*.49),H-11,136,17,3);
                    if (Depth>760)
                    {
                        B("honey",X,Dir*(Hall+218),H-12,102,11,4);
                        Light(X,Dir*(Hall+235),FMath::Min(H-28,310.),470,575);
                    }
                    if (Count<=7 || J%2==0)
                        Light(X,Dir*(Hall+Extra+RoomDepth*.66),FMath::Min(H-28,315.),555,
                              H<250?490:825,(Use==3 || Use==8 || Use==11));
                    // Flights and corridors retain both a ceiling light
                    // and a broken strip of enamel wayfinding at floor level.
                    B("brass",X,Dir*(Hall-22),.65,Bay-16,4,1);
                    B("steel",X,Dir*(Hall-36),H-6,Bay-1,7,8);
                    if ((J+Side+Index)%3!=0)
                        B("honey",X,Dir*(Hall-36),H-11,117,4,3);
                }
            }
        }
        else
        {
            // Only a handful of split wings and service towers are too
            // narrow for a cross-hall. Keep the lift turning circle clear.
            if (D>=380 && W>=158)
            {
                for (const double Side:{-1.,1.})
                {
                    Furnish({FMath::Min(665.,2*W-44),FMath::Min(640.,D-165),H-5,
                             House.Style,Level.Floor,Seed+(Side>0?77:37)},
                            Side*143,0,Side<0?180:0);
                    Light(Side*(D+125)*.5,0,H-35,490,720);
                }
            }
            else
            {
                // Short setbacks (including the Empire State crown) fit
                // their work stations along the sides, facing the lift.
                for (double Side:{-1.,1.})
                {
                    const double Reach=FMath::Min(295.,W-125.);
                    Furnish({D*2-44,Reach,H-5,Side<0?House.Style:RoomUse(1),Level.Floor,
                             Seed+(Side>0?77:37)},0,Side*(W-20-Reach),Side*90);
                    Light(0,Side*(W-160),H-37,455,555);
                }
            }
        }
        for (double Side:{-1.,1.})
        {
            const double X=Side*(D-65)*.64;
            B("warm",X,0,H-8,20,159,4);
            Light(X,0,FMath::Min(284.,H-42.),465,530,Side>0);
        }
    }

    void Build()
    {
        if (Index)
        {
            Deck(-3,House.Stairs(),true);
            Deck(H+3,House.Stairs() && Index+1<House.Stops.Num(),false);
            Perimeter();
            Rooms();
        }
        if (House.Stairs()) Stairs();
        else Lift();
        for (auto& Pair:Groups) Pair.Value->RegisterComponent();
    }
};
}

AActor* Assemble(UWorld* World,const FBuilding& Building,int32 Index)
{
    const auto& Stop=Building.Stops[Index];
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags|=RF_Transient;
    AActor* Floor=World->SpawnActor<AActor>(Spawn);
    if (!Floor) return nullptr;
    Floor->Tags.Add(TEXT("CityStorey"));
    auto* Root=NewObject<USceneComponent>(Floor);
    Floor->SetRootComponent(Root);
    Root->SetWorldLocationAndRotation(Stop.Base,Building.Rotation);
    Root->RegisterComponent();
    FFitOut(Floor,Building,Index).Build();
    return Floor;
}
}
