#include "HomesteadStorage.h"

#include "CitySupplies.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"

void InstallHomesteadStorage(UWorld* World)
{
    auto* Supplies=World ? World->GetSubsystem<UCitySupplies>() : nullptr;
    if (!Supplies) return;

    // Both farm layouts retain these fitted rooms. Follow the actual meshes
    // so a missing or hidden room never leaves a bank of floating drawers.
    using S=ECitySupply;
    for (TActorIterator<AStaticMeshActor> It(World);It;++It)
    {
        const auto* Part=It->GetStaticMeshComponent();
        if (It->IsHidden() || !Part || !Part->IsVisible() || !Part->GetStaticMesh()) continue;
        const FName Name=Part->GetStaticMesh()->GetFName();
        if (Name!="SM_HomeFit" && Name!="SM_AnnexFit") continue;

        // Tools/Homestead/install.py rotates both FBXs by 90 degrees.
        // Use north/east/up centimetres from each pivot. The back of each
        // 3 cm front meets the outermost edge of the baked handle.
        const FTransform Room=FTransform(FRotator(0,-90,0),FVector::ZeroVector)*Part->GetComponentTransform();
        auto Front=[&](FVector At,FVector2D Size,bool Door,S Kind,int32 Count,bool Reversed=false)
        {
            At.X+=Reversed ? 1.5 : -1.5;
            const FTransform Face(FRotator(0,Reversed ? 180 : 0,0),At);
            Supplies->PlaceStorage(*It,Face*Room,Size,Door,Kind,Count);
        };

        if (Name=="SM_AnnexFit")
        {
            // The 03 dispatch desk has two banks below the display.
            for (double East : {167.,323.})
            {
                Front({-230,East,27},{54,26},false,S::Ammo556,6);
                Front({-230,East,54},{54,17},false,East==167 ? S::Crackers : S::Bread,1);
                Front({-230,East,77},{54,17},false,S::Medkit,East==167 ? 1 : 0);
            }
            continue;
        }

        // Kitchen drawers, then the lower and upper refrigerator doors.
        for (int32 I=0;I<5;++I)
        {
            const double East=-346+67*I;
            Front({328,East,34},{65,46},false,I%2 ? S::Bread : S::Crackers,I==4 ? 0 : 1);
            Front({328,East,72},{65,25},false,I%2 ? S::Crackers : S::Apple,I==2 ? 0 : 1);
        }
        Front({306.5,-429,41},{81,61},true,S::Rice,1);
        Front({306.5,-429,135},{81,122},true,S::Water,1);

        // The study cupboard faces north, opposite the kitchen.
        Front({-307,210,37},{75,58},true,S::Ammo556,6,true);
        Front({-307,288,37},{75,58},true,S::Medkit,1,true);
        Front({-307,366,37},{75,58},true,S::Crackers,0,true);

        // Under the quilt and below the bedside radio.
        Front({165.5,317,24},{81,19},false,S::Crackers,1);
        Front({165.5,407,24},{81,19},false,S::Apple,0);
        Front({320.5,225,38},{60,35},false,S::Medkit,1);
    }
}
