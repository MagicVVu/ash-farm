#include "SupplyFurniture.h"
#include "FieldPanels.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Actor.h"

namespace
{
enum class EFitting { Liner, Drawer, LeftDoor, RightDoor, Shelf };

// Share a single mesh across matching furniture, including its brass pull,
// label, rivets and folded tray. All dimensions are in cabinet-local cm.
UStaticMesh* FittingMesh(EFitting Part,double W,double H)
{
    using namespace AshMotorArt;
    static TMap<FIntVector,TWeakObjectPtr<UStaticMesh>> Models;
    const FIntVector Key(int32(Part),FMath::RoundToInt32(W*10),FMath::RoundToInt32(H*10));
    if (auto* Mesh=Models.FindRef(Key).Get()) return Mesh;
    FSheet Art;
    if (Part==EFitting::Liner)
    {
        // Opaque recess covers old handles painted into the street meshes.
        Art.Panel(Charcoal,{5,0,0},{9,W,H},1);
        for (int S:{-1,1})
            Art.Panel(Iron,{.3,S*(W/2-.9),0},{1,1.8,H},1);
        if (H>60)
            for (int S:{-1,1})
                Art.Panel(Iron,{.1,0,S*H*.33},{1.3,W-2,2.4},1);
    }
    else if (Part==EFitting::Shelf)
    {
        Art.Panel(Iron,{0,0,-1.2},{25,W,2.4},1);
        Art.Panel(Bone,{-12,0,-.7},{1.4,W,2.6},1);
        for (int S:{-1,1}) Art.Panel(Alloy,{0,S*(W/2-1),1},{24,2,3},1);
    }
    else if (Part==EFitting::Drawer)
    {
        Art.Panel(Iron,{-1,0,0},{2.6,W,H},1);
        Art.Panel(Alloy,{-2.4,0,0},{.7,W-2,H-2},1);
        const double Z=H*.14, Grip=FMath::Min(13.,W*.22);
        for (int S:{-1,1})
        {
            Art.Rod(Charcoal,{-2,S*Grip,Z},{-6,S*Grip,Z},1.7,8);
            Art.Panel(Iron,{19,S*(W*.5-2),-H*.21},{39,1.6,H*.48},1);
            Art.Panel(Bone,{19,S*(W*.5-1),-H*.18},{37,.6,1},1);
        }
        Art.Rod(Copper,{-6,-Grip,Z},{-6,Grip,Z},1.3);
        Art.Panel(Charcoal,{19,0,-H*.5+1.6},{39,W-3,2},1);
        Art.Panel(Iron,{38,0,-H*.2},{1.5,W-2,H*.5},1);
        Art.Panel(Bone,{-2.9,0,-H*.24},{.4,13,2.3},1);
        Art.Panel(Copper,{-3.2,-5,-H*.24},{.3,2,2.3},1);
    }
    else
    {
        const double S=Part==EFitting::LeftDoor?1.:-1.;
        Art.Panel(Alloy,{-1,0,0},{2.8,W-.6,H},1);
        Art.Panel(Iron,{-2.5,0,0},{.5,W-4,H-5},1);
        Art.Panel(Alloy,{-2.9,0,0},{.5,W-5,H-6},1);
        const double Grip=S*(W*.5-6), Reach=FMath::Min(10.,H*.16);
        for (int End:{-1,1})
        {
            Art.Rod(Charcoal,{-3,Grip,End*Reach},{-7,Grip,End*Reach},1.7);
            Art.Rod(Iron,{-2,-S*(W*.5-1),End*H*.34-3},{-2,-S*(W*.5-1),End*H*.34+3},1.4);
        }
        Art.Rod(Copper,{-7,Grip,-Reach},{-7,Grip,Reach},1.5);
        if (H>65)
        {
            for (int I=0;I<3;++I)
            {
                const double Z=H*.39-4*I;
                Art.Panel(Charcoal,{-3.3,0,Z},{.6,W*.52,2.5},1);
                Art.Panel(Bone,{-3.7,0,Z+1.2},{1.8,W*.52,.6},1);
            }
            Art.Panel(Bone,{-3.3,-S*W*.17,H*.16},{.6,W*.32,7},1);
            Art.Panel(Copper,{-3.7,-S*W*.17,H*.16-1},{.5,W*.24,1.5},1);
        }
    }
    auto* Result=Art.Bake();
    Models.Add(Key,Result);
    return Result;
}
}

void FStorageMotion::Build(AActor* Stand,const FStorageFront& InFront)
{
    Front=InFront;
    Closed=Stand->GetActorTransform();
    const double W=Front.Size.X,H=Front.Size.Y;
    auto Add=[&](EFitting Part,double Width,double Height)
    {
        auto* C=NewObject<UStaticMeshComponent>(Stand,NAME_None,RF_Transient);
        C->SetupAttachment(Stand->GetRootComponent());
        C->SetStaticMesh(FittingMesh(Part,Width,Height));
        C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        C->SetGenerateOverlapEvents(false);
        C->SetCanEverAffectNavigation(false);
        C->SetAffectDistanceFieldLighting(false);
        C->SetVisibleInRayTracing(false);
        C->RegisterComponent();
        return C;
    };
    if (auto* Existing=Front.Existing.Get())
    {
        Original=Existing->GetComponentTransform();
        Existing->SetMobility(EComponentMobility::Movable);
        Panel=Existing;
    }
    else
    {
        Add(EFitting::Liner,W,H);
        // Split wide doors so they clear nearby desks and adjacent cabinets.
        if (Front.Door && W>56) Other=Add(EFitting::RightDoor,W*.5,H);
        Panel=Add(Front.Door?EFitting::LeftDoor:EFitting::Drawer,Width(),H);
    }
    if (Front.Door) Shelf=Add(EFitting::Shelf,W-6,0);
}

FTransform FStorageMotion::Face(bool Second) const
{
    const double T=FMath::SmoothStep(0.,Front.Door?.75:1.,double(Progress));
    if (!Front.Door)
        return FTransform(FVector(-(Front.Existing.IsValid()?47.:37.)*T,0,0))*Closed;
    const double S=Second?-1.:1.;
    const FVector Hinge(Front.Existing.IsValid()?-2.:0.,-S*(Front.Size.X*.5-1),0);
    const FVector Center(0,-S*(Front.Size.X-Width())*.5,0);
    const FQuat Rotate=FRotator(0,S*T*90,0).Quaternion();
    return FTransform(Rotate,Hinge+Rotate.RotateVector(Center-Hinge))*Closed;
}

FTransform FStorageMotion::Tray() const
{
    if (Front.Door)
    {
        // The pull-out shelf stays behind the doors until both leaves clear it.
        const double T=FMath::SmoothStep(.58,1.,double(Progress));
        return FTransform(FVector(14-27*T,0,-FMath::Min(15.,Front.Size.Y*.29)))*Closed;
    }
    const bool SeedDrawer=Front.Existing.IsValid();
    return FTransform(FVector(SeedDrawer?23.:18.,0,SeedDrawer?-9.:-Front.Size.Y*.5+2.6))*Face();
}

void FStorageMotion::Position(AActor* Item)
{
    const FTransform Pose=Face();
    if (auto* Part=Panel.Get())
        Part->SetWorldTransform(Front.Existing.IsValid()?Original.GetRelativeTransform(Closed)*Pose:Pose);
    if (auto* Part=Other.Get()) Part->SetWorldTransform(Face(true));
    const FTransform Base=Tray();
    if (auto* Part=Shelf.Get()) Part->SetWorldTransform(Base);
    if (Item) Item->SetActorTransform(Base);
}

void FStorageMotion::Restore()
{
    if (auto* Existing=Front.Existing.Get()) Existing->SetWorldTransform(Original);
}
